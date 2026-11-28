// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)
// minlaunch: a minimal game launcher for ROCKNIX.
// Reads ROCKNIX's generated es_systems.cfg and launches games through the
// same command EmulationStation would use, so every emulator keeps working.

#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MINLAUNCH_VERSION "0.2.0"
#define MAX_SYSTEMS 256
#define MAX_EXTS 64
#define MAX_DEPTH 16
#define MAX_RECENTS 30
#define LABEL_MAX 256

/* ---------- configuration ---------- */

static struct {
  const char *es_systems;
  const char *home;
  const char *system_cfg;
  const char *defaults;
  const char *savestates;
  const char *font;
  const char *ra_overrides;
  const char *ra_tmp;
  const char *switch_cmd;
  int confirm_east;
  int dry_run;
} cfg;

static const char *env_or(const char *k, const char *d) {
  const char *v = getenv(k);
  return (v && *v) ? v : d;
}

static int file_exists(const char *p) {
  struct stat st;
  return p && stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

static int dir_exists(const char *p) {
  struct stat st;
  return p && stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static char *read_file(const char *path, size_t *len) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n < 0) { fclose(f); return NULL; }
  char *buf = malloc((size_t)n + 1);
  if (!buf) { fclose(f); return NULL; }
  size_t got = fread(buf, 1, (size_t)n, f);
  fclose(f);
  buf[got] = 0;
  if (len) *len = got;
  return buf;
}

static void mkdirs(const char *path) {
  char tmp[PATH_MAX];
  snprintf(tmp, sizeof tmp, "%s", path);
  for (char *p = tmp + 1; *p; p++) {
    if (*p == '/') { *p = 0; mkdir(tmp, 0755); *p = '/'; }
  }
  mkdir(tmp, 0755);
}

/* ---------- systems (es_systems.cfg) ---------- */

typedef struct {
  char name[64];
  char fullname[128];
  char path[PATH_MAX];
  char command[1024];
  char exts[MAX_EXTS][16];
  int n_ext;
  char emulator[64];
  char core[64];
  int has_content;
  int shortcuts_only;
} System;

static System g_sys[MAX_SYSTEMS];
static int g_nsys;

static void xml_decode(char *s) {
  static const struct { const char *ent; char c; } ents[] = {
    {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''},
  };
  char *w = s;
  for (char *r = s; *r;) {
    int done = 0;
    if (*r == '&') {
      for (size_t i = 0; i < sizeof ents / sizeof ents[0]; i++) {
        size_t l = strlen(ents[i].ent);
        if (!strncmp(r, ents[i].ent, l)) { *w++ = ents[i].c; r += l; done = 1; break; }
      }
    }
    if (!done) *w++ = *r++;
  }
  *w = 0;
}

static void trim(char *s) {
  char *b = s;
  while (*b && isspace((unsigned char)*b)) b++;
  if (b != s) memmove(s, b, strlen(b) + 1);
  size_t n = strlen(s);
  while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}

/* Copies the text of <tag>...</tag> found in [from, end) into out. */
static int xml_tag(const char *from, const char *end, const char *tag, char *out, size_t n) {
  char open[64], close[64];
  snprintf(open, sizeof open, "<%s>", tag);
  snprintf(close, sizeof close, "</%s>", tag);
  const char *a = strstr(from, open);
  if (!a || a >= end) return 0;
  a += strlen(open);
  const char *b = strstr(a, close);
  if (!b || b > end) return 0;
  size_t l = (size_t)(b - a);
  if (l >= n) l = n - 1;
  memcpy(out, a, l);
  out[l] = 0;
  xml_decode(out);
  trim(out);
  return 1;
}

static void parse_default_core(System *s, const char *a, const char *end) {
  char first_emu[64] = "", first_core[64] = "";
  const char *p = a;
  while ((p = strstr(p, "<emulator")) && p < end) {
    const char *eend = strstr(p, "</emulator>");
    if (!eend || eend > end) break;
    char emu[64] = "";
    const char *nm = strstr(p, "name=\"");
    if (nm && nm < eend) {
      nm += 6;
      const char *q = strchr(nm, '"');
      if (q) snprintf(emu, sizeof emu, "%.*s", (int)(q - nm), nm);
    }
    const char *c = p;
    while ((c = strstr(c, "<core")) && c < eend) {
      if (c[5] != '>' && c[5] != ' ') { c += 5; continue; }
      const char *gt = strchr(c, '>');
      const char *ce = strstr(c, "</core>");
      if (!gt || !ce || ce > eend) break;
      char core[64];
      snprintf(core, sizeof core, "%.*s", (int)(ce - gt - 1), gt + 1);
      trim(core);
      if (!first_core[0]) {
        snprintf(first_emu, sizeof first_emu, "%s", emu);
        snprintf(first_core, sizeof first_core, "%s", core);
      }
      const char *def = strstr(c, "default=\"true\"");
      if (def && def < gt) {
        snprintf(s->emulator, sizeof s->emulator, "%s", emu);
        snprintf(s->core, sizeof s->core, "%s", core);
        return;
      }
      c = ce + 7;
    }
    p = eend + 11;
  }
  snprintf(s->emulator, sizeof s->emulator, "%s", first_emu);
  snprintf(s->core, sizeof s->core, "%s", first_core);
}

static void load_systems(void) {
  char *xml = read_file(cfg.es_systems, NULL);
  if (!xml) xml = read_file("/etc/emulationstation/es_systems.cfg", NULL);
  if (!xml) { fprintf(stderr, "minlaunch: cannot read %s\n", cfg.es_systems); return; }
  const char *p = xml;
  while (g_nsys < MAX_SYSTEMS && (p = strstr(p, "<system>"))) {
    const char *end = strstr(p, "</system>");
    if (!end) break;
    System *s = &g_sys[g_nsys];
    memset(s, 0, sizeof *s);
    char ext[1024] = "";
    xml_tag(p, end, "name", s->name, sizeof s->name);
    xml_tag(p, end, "fullname", s->fullname, sizeof s->fullname);
    xml_tag(p, end, "path", s->path, sizeof s->path);
    xml_tag(p, end, "command", s->command, sizeof s->command);
    xml_tag(p, end, "extension", ext, sizeof ext);
    char *sp = NULL;
    for (char *tok = strtok_r(ext, " \t\n", &sp); tok && s->n_ext < MAX_EXTS; tok = strtok_r(NULL, " \t\n", &sp)) {
      int dup = 0;
      for (int i = 0; i < s->n_ext; i++) if (!strcasecmp(s->exts[i], tok)) dup = 1;
      if (!dup) snprintf(s->exts[s->n_ext++], 16, "%s", tok);
    }
    parse_default_core(s, p, end);
    if (!s->fullname[0]) memcpy(s->fullname, s->name, sizeof s->name);
    if (s->name[0] && s->path[0] && s->command[0]) g_nsys++;
    p = end + 9;
  }
  free(xml);
}

static System *find_sys(const char *name) {
  for (int i = 0; i < g_nsys; i++) if (!strcmp(g_sys[i].name, name)) return &g_sys[i];
  return NULL;
}

static int is_tools(const System *s) { return !strcmp(s->name, "tools"); }

static const char *ext_of(const char *name) {
  const char *d = strrchr(name, '.');
  return d && d != name ? d : NULL;
}

static int ext_match(const System *s, const char *name) {
  const char *e = ext_of(name);
  if (!e) return 0;
  for (int i = 0; i < s->n_ext; i++) if (!strcasecmp(s->exts[i], e)) return 1;
  return 0;
}

/* ---------- display names ---------- */

static void strip_ext(const char *name, char *out, size_t n) {
  snprintf(out, n, "%s", name);
  char *d = strrchr(out, '.');
  if (d && d != out) *d = 0;
}

/* "Some Game (USA) [!].gba" -> "Some Game" */
static void clean_name(const char *file, int is_file, char *out, size_t n) {
  char base[LABEL_MAX];
  if (is_file) strip_ext(file, base, sizeof base);
  else snprintf(base, sizeof base, "%s", file);
  char *w = out, *wend = out + n - 1;
  int depth = 0;
  for (const char *r = base; *r && w < wend; r++) {
    if (*r == '(' || *r == '[') { depth++; continue; }
    if ((*r == ')' || *r == ']') && depth) { depth--; continue; }
    if (!depth) *w++ = *r;
  }
  *w = 0;
  /* collapse runs of spaces */
  char *a = out, *b = out;
  int sp = 0;
  for (; *a; a++) {
    if (*a == ' ') { if (!sp) *b++ = ' '; sp = 1; }
    else { *b++ = *a; sp = 0; }
  }
  *b = 0;
  trim(out);
  if (!out[0]) snprintf(out, n, "%s", base);
}

/* ---------- lists ---------- */

typedef enum { K_SYSTEM, K_DIR, K_ROM, K_RECENTS, K_ACTION } Kind;

typedef struct {
  Kind kind;
  int sys;
  char label[LABEL_MAX];
  char *path;
  signed char resume; /* cached: -1 unknown */
} Entry;

typedef struct {
  Entry *v;
  int n, cap;
  int sel, top;
  Kind ctx;
  int sys;
  char *path;
  /* animation state */
  float a_pos, a_top, a_w;
  int a_ready, last_sel;
  double sel_t0, t_enter;
} List;

static List g_stack[MAX_DEPTH];
static int g_depth = -1;

static void list_add(List *l, Kind k, int sys, const char *label, const char *path) {
  if (l->n == l->cap) {
    l->cap = l->cap ? l->cap * 2 : 64;
    l->v = realloc(l->v, sizeof(Entry) * (size_t)l->cap);
  }
  Entry *e = &l->v[l->n++];
  e->kind = k;
  e->sys = sys;
  snprintf(e->label, sizeof e->label, "%s", label);
  e->path = path ? strdup(path) : NULL;
  e->resume = -1;
}

static void list_free(List *l) {
  for (int i = 0; i < l->n; i++) free(l->v[i].path);
  free(l->v);
  free(l->path);
  memset(l, 0, sizeof *l);
}

static int cmp_label(const void *a, const void *b) {
  const Entry *x = a, *y = b;
  int c = strcasecmp(x->label, y->label);
  return c ? c : strcmp(x->path ? x->path : "", y->path ? y->path : "");
}

/* Names that hold scraped media rather than games. */
static int skip_dir(const char *n) {
  static const char *names[] = {"images", "imgs", "videos", "manuals", "media", "downloaded_images",
                                "downloaded_videos", "snaps", "boxart", "screenshots", "titles", NULL};
  for (int i = 0; names[i]; i++) if (!strcasecmp(n, names[i])) return 1;
  return 0;
}

/* ROCKNIX ships some systems with launcher symlinks into /usr (e.g. the music player). */
static int is_builtin_shortcut(const char *path) {
  struct stat st;
  char t[PATH_MAX];
  if (lstat(path, &st) != 0 || !S_ISLNK(st.st_mode)) return 0;
  ssize_t n = readlink(path, t, sizeof t - 1);
  if (n <= 0) return 0;
  t[n] = 0;
  return !strncmp(t, "/usr/", 5);
}

static int has_content(const System *s, const char *dir, int depth) {
  DIR *d = opendir(dir);
  if (!d) return 0;
  struct dirent *de;
  int found = 0;
  while (!found && (de = readdir(d))) {
    if (de->d_name[0] == '.') continue;
    char p[PATH_MAX];
    snprintf(p, sizeof p, "%s/%s", dir, de->d_name);
    int isdir = de->d_type == DT_DIR || (de->d_type == DT_UNKNOWN && dir_exists(p));
    if (isdir) {
      if (depth > 0 && !skip_dir(de->d_name) && has_content(s, p, depth - 1)) found = 1;
    } else if (ext_match(s, de->d_name) && !is_builtin_shortcut(p)) {
      found = 1;
    }
  }
  closedir(d);
  return found;
}

/* Collects file names referenced by .m3u playlists and .cue sheets, so the
   individual discs and tracks can be hidden behind them. */
typedef struct { char **v; int n, cap; } StrSet;

static void set_add(StrSet *s, const char *str) {
  if (s->n == s->cap) {
    s->cap = s->cap ? s->cap * 2 : 32;
    s->v = realloc(s->v, sizeof(char *) * (size_t)s->cap);
  }
  s->v[s->n++] = strdup(str);
}

static int set_has(const StrSet *s, const char *str) {
  for (int i = 0; i < s->n; i++) if (!strcmp(s->v[i], str)) return 1;
  return 0;
}

static void set_free(StrSet *s) {
  for (int i = 0; i < s->n; i++) free(s->v[i]);
  free(s->v);
  memset(s, 0, sizeof *s);
}

static void collect_refs(const char *file, int is_cue, StrSet *refs) {
  char *txt = read_file(file, NULL);
  if (!txt) return;
  char *sp = NULL;
  for (char *line = strtok_r(txt, "\r\n", &sp); line; line = strtok_r(NULL, "\r\n", &sp)) {
    char ref[PATH_MAX] = "";
    if (is_cue) {
      char *f = strstr(line, "FILE");
      if (!f) continue;
      char *q1 = strchr(f, '"');
      char *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
      if (!q1 || !q2) continue;
      snprintf(ref, sizeof ref, "%.*s", (int)(q2 - q1 - 1), q1 + 1);
    } else {
      snprintf(ref, sizeof ref, "%s", line);
      trim(ref);
      if (!ref[0] || ref[0] == '#') continue;
    }
    const char *slash = strrchr(ref, '/');
    set_add(refs, slash ? slash + 1 : ref);
  }
  free(txt);
}

static void scan_dir(List *out, int sysi, const char *dir) {
  const System *s = &g_sys[sysi];
  DIR *d = opendir(dir);
  if (!d) return;
  StrSet names = {0}, refs = {0};
  struct dirent *de;
  while ((de = readdir(d))) {
    if (de->d_name[0] == '.') continue;
    set_add(&names, de->d_name);
  }
  closedir(d);

  for (int i = 0; i < names.n; i++) {
    const char *e = ext_of(names.v[i]);
    if (!e) continue;
    int cue = !strcasecmp(e, ".cue"), m3u = !strcasecmp(e, ".m3u");
    if ((cue || m3u) && ext_match(s, names.v[i])) {
      char p[PATH_MAX];
      snprintf(p, sizeof p, "%s/%s", dir, names.v[i]);
      collect_refs(p, cue, &refs);
    }
  }

  int start = out->n;
  for (int i = 0; i < names.n; i++) {
    const char *nm = names.v[i];
    char p[PATH_MAX], label[LABEL_MAX];
    snprintf(p, sizeof p, "%s/%s", dir, nm);
    if (dir_exists(p)) {
      if (skip_dir(nm)) continue;
      char m3u[PATH_MAX];
      snprintf(m3u, sizeof m3u, "%s/%s.m3u", p, nm);
      clean_name(nm, 0, label, sizeof label);
      if (file_exists(m3u) && ext_match(s, m3u)) list_add(out, K_ROM, sysi, label, m3u);
      else if (has_content(s, p, 2)) list_add(out, K_DIR, sysi, nm, p);
    } else if (is_tools(s) && !strcasecmp(nm, "Switch to Minimal UI.sh")) {
      continue;
    } else if (ext_match(s, nm) && !set_has(&refs, nm)) {
      if (is_tools(s)) strip_ext(nm, label, sizeof label);
      else clean_name(nm, 1, label, sizeof label);
      list_add(out, K_ROM, sysi, label, p);
    }
  }
  set_free(&names);
  set_free(&refs);

  qsort(out->v + start, (size_t)(out->n - start), sizeof(Entry), cmp_label);

  /* Two games that clean to the same name keep their full file names. */
  for (int i = start; i < out->n; i++) {
    int j = i;
    while (j + 1 < out->n && !strcasecmp(out->v[j + 1].label, out->v[i].label)) j++;
    if (j > i) {
      for (int k = i; k <= j; k++) {
        if (out->v[k].kind != K_ROM) continue;
        const char *b = strrchr(out->v[k].path, '/');
        strip_ext(b ? b + 1 : out->v[k].path, out->v[k].label, LABEL_MAX);
      }
    }
    i = j;
  }
}

/* ---------- recents & resume ---------- */

typedef struct { char sys[64]; char path[PATH_MAX]; } Recent;
static Recent g_recent[MAX_RECENTS];
static int g_nrecent;

static void path_in_home(const char *file, char *out, size_t n) {
  snprintf(out, n, "%s/%s", cfg.home, file);
}

static void load_recents(void) {
  char p[PATH_MAX];
  path_in_home("recent.txt", p, sizeof p);
  g_nrecent = 0;
  FILE *f = fopen(p, "r");
  if (!f) return;
  char line[PATH_MAX + 80];
  while (g_nrecent < MAX_RECENTS && fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    char *tab = strchr(line, '\t');
    if (!tab) continue;
    *tab = 0;
    Recent *r = &g_recent[g_nrecent];
    snprintf(r->sys, sizeof r->sys, "%s", line);
    snprintf(r->path, sizeof r->path, "%s", tab + 1);
    if (find_sys(r->sys) && file_exists(r->path)) g_nrecent++;
  }
  fclose(f);
}

static void save_recents(void) {
  char p[PATH_MAX];
  mkdirs(cfg.home);
  path_in_home("recent.txt", p, sizeof p);
  FILE *f = fopen(p, "w");
  if (!f) return;
  for (int i = 0; i < g_nrecent; i++) fprintf(f, "%s\t%s\n", g_recent[i].sys, g_recent[i].path);
  fclose(f);
}

static void add_recent(const char *sys, const char *path) {
  int at = -1;
  for (int i = 0; i < g_nrecent; i++)
    if (!strcmp(g_recent[i].path, path)) { at = i; break; }
  if (at < 0) at = g_nrecent < MAX_RECENTS ? g_nrecent++ : MAX_RECENTS - 1;
  memmove(&g_recent[1], &g_recent[0], sizeof(Recent) * (size_t)at);
  snprintf(g_recent[0].sys, sizeof g_recent[0].sys, "%s", sys);
  snprintf(g_recent[0].path, sizeof g_recent[0].path, "%s", path);
  save_recents();
}

/* RetroArch names the auto state after the content file, minus its extension. */
static void state_path(const System *s, const char *rom, char *out, size_t n) {
  const char *b = strrchr(rom, '/');
  char base[PATH_MAX];
  strip_ext(b ? b + 1 : rom, base, sizeof base);
  snprintf(out, n, "%s/%s/%s.state.auto", cfg.savestates, s->name, base);
}

static int can_resume(const System *s, const char *rom) {
  char p[PATH_MAX];
  state_path(s, rom, p, sizeof p);
  return file_exists(p);
}

/* ---------- system.cfg lookups (per-system / per-game emulator choice) ---------- */

static int setting_in(const char *file, const char *key, char *out, size_t n) {
  char *txt = read_file(file, NULL);
  if (!txt) return 0;
  size_t kl = strlen(key);
  int found = 0;
  char *sp = NULL;
  for (char *line = strtok_r(txt, "\n", &sp); line; line = strtok_r(NULL, "\n", &sp)) {
    if (!strncmp(line, key, kl) && line[kl] == '=') {
      snprintf(out, n, "%s", line + kl + 1);
      trim(out);
      found = out[0] != 0;
    }
  }
  free(txt);
  return found;
}

static int setting(const char *key, char *out, size_t n) { return setting_in(cfg.system_cfg, key, out, n); }

/* Emulator choice: es_systems default, then minlaunch's defaults, then the user's system.cfg. */
static void resolve_core(const System *s, const char *rom, char *emu, char *core, size_t n) {
  snprintf(emu, n, "%s", s->emulator);
  snprintf(core, n, "%s", s->core);
  char key[PATH_MAX + 128], v[128];
  snprintf(key, sizeof key, "%s.emulator", s->name);
  if (setting(key, v, sizeof v)) {
    snprintf(emu, n, "%s", v);
  } else if (setting_in(cfg.defaults, key, v, sizeof v)) {
    snprintf(emu, n, "%s", v);
    snprintf(key, sizeof key, "%s.core", s->name);
    if (setting_in(cfg.defaults, key, v, sizeof v)) snprintf(core, n, "%s", v);
  }
  snprintf(key, sizeof key, "%s.core", s->name);
  if (setting(key, v, sizeof v)) snprintf(core, n, "%s", v);
  const char *b = strrchr(rom, '/');
  b = b ? b + 1 : rom;
  snprintf(key, sizeof key, "%s[\"%s\"].emulator", s->name, b);
  if (setting(key, v, sizeof v)) snprintf(emu, n, "%s", v);
  snprintf(key, sizeof key, "%s[\"%s\"].core", s->name, b);
  if (setting(key, v, sizeof v)) snprintf(core, n, "%s", v);
}

/* ---------- launching ---------- */

static volatile sig_atomic_t g_term;

static void on_term(int sig) { (void)sig; g_term = 1; }

static void shell_quote(const char *s, char *out, size_t n) {
  size_t w = 0;
  if (w < n - 1) out[w++] = '\'';
  for (; *s && w < n - 5; s++) {
    if (*s == '\'') { memcpy(out + w, "'\\''", 4); w += 4; }
    else out[w++] = *s;
  }
  if (w < n - 1) out[w++] = '\'';
  out[w] = 0;
}

static void build_command(const System *s, const char *rom, char *out, size_t n) {
  char emu[64], core[64], qrom[PATH_MAX * 2], base[PATH_MAX];
  resolve_core(s, rom, emu, core, sizeof emu);
  shell_quote(rom, qrom, sizeof qrom);
  const char *b = strrchr(rom, '/');
  strip_ext(b ? b + 1 : rom, base, sizeof base);
  char qbase[PATH_MAX * 2];
  shell_quote(base, qbase, sizeof qbase);
  const struct { const char *tok; const char *val; } subs[] = {
    {"%ROM_RAW%", rom}, {"%ROM%", qrom}, {"%BASENAME%", qbase}, {"%SYSTEM%", s->name},
    {"%CORE%", core}, {"%EMULATOR%", emu}, {"%CONTROLLERSCONFIG%", ""}, {"%HOME%", "/storage"},
  };
  /* Without ROCKNIX's runemu.sh change in the system image, a patched copy can stand in for it. */
  const char *runemu = getenv("MINLAUNCH_RUNEMU"), *stock = "/usr/bin/runemu.sh";
  size_t w = 0;
  for (const char *p = s->command; *p && w < n - 1;) {
    int hit = 0;
    if (runemu && *runemu && !strncmp(p, stock, strlen(stock))) {
      w += (size_t)snprintf(out + w, n - w, "%s", runemu);
      if (w >= n) w = n - 1;
      p += strlen(stock);
      continue;
    }
    if (*p == '%') {
      for (size_t i = 0; i < sizeof subs / sizeof subs[0]; i++) {
        size_t l = strlen(subs[i].tok);
        if (!strncmp(p, subs[i].tok, l)) {
          w += (size_t)snprintf(out + w, n - w, "%s", subs[i].val);
          if (w >= n) w = n - 1;
          p += l;
          hit = 1;
          break;
        }
      }
    }
    if (!hit) out[w++] = *p++;
  }
  out[w] = 0;
}

static void write_ra_append(int resume) {
  FILE *f = fopen(cfg.ra_tmp, "w");
  if (!f) return;
  size_t len = 0;
  char *ov = read_file(cfg.ra_overrides, &len);
  if (ov) {
    fwrite(ov, 1, len, f);
    if (len && ov[len - 1] != '\n') fputc('\n', f);
    free(ov);
  }
  fprintf(f, "savestate_auto_save = \"true\"\n");
  fprintf(f, "savestate_auto_load = \"%s\"\n", resume ? "true" : "false");
  fclose(f);
}

/* Time in ms: the clock when interactive, advanced frame by frame with --script. */
static double g_now;

static char g_toast[256];
static double g_toast_until;
static void launch_anim(int sysi, const char *rom);

static void toast(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(g_toast, sizeof g_toast, fmt, ap);
  va_end(ap);
  g_toast_until = g_now + 3500;
}

static int run_shell(const char *cmd) {
  pid_t pid = fork();
  if (pid < 0) return -1;
  if (pid == 0) {
    signal(SIGTERM, SIG_DFL);
    signal(SIGINT, SIG_DFL);
    execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
    _exit(127);
  }
  int st = 0;
  while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
  return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + (WIFSIGNALED(st) ? WTERMSIG(st) : 0);
}

static int shutting_down(void) {
  return g_term || access("/run/nologin", F_OK) == 0;
}

static void launch(int sysi, const char *rom, int resume) {
  const System *s = &g_sys[sysi];
  int history = !is_tools(s) && !is_builtin_shortcut(rom);
  char cmd[PATH_MAX * 3];
  build_command(s, rom, cmd, sizeof cmd);
  write_ra_append(resume);
  setenv("MINLAUNCH_RA_APPEND", cfg.ra_tmp, 1);

  if (history) add_recent(s->name, rom);
  char last[PATH_MAX];
  path_in_home("last.txt", last, sizeof last);
  FILE *f = history ? fopen(last, "w") : NULL;
  if (f) { fprintf(f, "%s\t%s\n", s->name, rom); fclose(f); }

  launch_anim(sysi, rom);
  if (cfg.dry_run) {
    printf("LAUNCH %s%s\n", resume ? "[resume] " : "", cmd);
    fflush(stdout);
    unlink(last);
    return;
  }

  unlink("/tmp/launch_error.log");
  int rc = run_shell(cmd);
  if (!shutting_down()) unlink(last);
  if (rc != 0 && !shutting_down()) {
    char *err = read_file("/tmp/launch_error.log", NULL);
    if (err && err[0]) {
      err[strcspn(err, "\n")] = 0;
      toast("%s", err);
    } else if (rc == 127) {
      toast("Could not start the launcher command");
    }
    free(err);
  }
}

/* ---------- input ---------- */

typedef enum { B_NONE, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_X, B_Y, B_L1, B_R1, B_START, B_SELECT } Btn;

static Btn from_controller(Uint8 b) {
  int east = cfg.confirm_east;
  switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return B_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return B_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return B_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return B_RIGHT;
    case SDL_CONTROLLER_BUTTON_A: return east ? B_B : B_A;
    case SDL_CONTROLLER_BUTTON_B: return east ? B_A : B_B;
    case SDL_CONTROLLER_BUTTON_X: return east ? B_Y : B_X;
    case SDL_CONTROLLER_BUTTON_Y: return east ? B_X : B_Y;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return B_L1;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return B_R1;
    case SDL_CONTROLLER_BUTTON_START: return B_START;
    case SDL_CONTROLLER_BUTTON_BACK: return B_SELECT;
    default: return B_NONE;
  }
}

static Btn from_key(SDL_Keycode k) {
  switch (k) {
    case SDLK_UP: return B_UP;
    case SDLK_DOWN: return B_DOWN;
    case SDLK_LEFT: return B_LEFT;
    case SDLK_RIGHT: return B_RIGHT;
    case SDLK_RETURN: case SDLK_a: return B_A;
    case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_b: return B_B;
    case SDLK_x: return B_X;
    case SDLK_y: return B_Y;
    case SDLK_PAGEUP: case SDLK_q: return B_L1;
    case SDLK_PAGEDOWN: case SDLK_e: return B_R1;
    default: return B_NONE;
  }
}

static Btn from_name(const char *n) {
  static const char *names[] = {"", "up", "down", "left", "right", "a", "b", "x", "y", "l1", "r1", "start", "select"};
  for (int i = 1; i < (int)(sizeof names / sizeof names[0]); i++) if (!strcasecmp(n, names[i])) return (Btn)i;
  return B_NONE;
}

/* ---------- rendering ---------- */

static SDL_Renderer *R;
static SDL_Window *W;
static SDL_Surface *g_shot_surface;
static TTF_Font *f_big, *f_small, *f_head, *f_huge, *f_hero;
static int g_font_px;
static int g_dirty = 1;
static int g_animating; /* something is still moving: keep drawing frames */
static int g_snap;      /* next frame: every animation jumps to its end */
static double g_prev_frame;
static float g_dt;

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float ease_out(float t) { t = clampf(t, 0, 1); float u = 1 - t; return 1 - u * u * u; }
static float ease_in_out(float t) { t = clampf(t, 0, 1); return t < 0.5f ? 4 * t * t * t : 1 - powf(-2 * t + 2, 3) / 2; }

/* Progress 0..1 of an animation that started at t0 (t0 < 0: finished). */
static float since(double t0, float dur) {
  if (t0 < 0 || g_snap) return 1;
  float p = (float)((g_now - t0) / dur);
  if (p < 1) g_animating = 1;
  return clampf(p, 0, 1);
}

/* Glides v toward `to`; tau is the time constant in ms. */
static float approach(float v, float to, float tau, float eps) {
  if (g_snap) return to;
  v = to + (v - to) * expf(-g_dt / tau);
  if (fabsf(v - to) < eps) return to;
  g_animating = 1;
  return v;
}

typedef struct { float r, g, b; } RGB;

static RGB hex(Uint32 v) { return (RGB){(float)((v >> 16) & 255), (float)((v >> 8) & 255), (float)(v & 255)}; }
static RGB mix(RGB a, RGB b, float t) { return (RGB){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
static SDL_Color col(RGB c, float a) {
  return (SDL_Color){(Uint8)clampf(c.r, 0, 255), (Uint8)clampf(c.g, 0, 255), (Uint8)clampf(c.b, 0, 255), (Uint8)clampf(a * 255, 0, 255)};
}

static const RGB WHITE = {255, 255, 255}, INK = {14, 14, 18}, DIM = {150, 150, 160}, BG = {7, 7, 10};

/* ---------- system looks: an accent color and a short tag per system ---------- */

typedef struct { const char *name, *tag; Uint32 rgb; } Look;
static const Look k_looks[] = {
  {"gb", "GB", 0x9BBC0F},       {"gbc", "GBC", 0xB04AE0},      {"gba", "GBA", 0x6A5CF5},
  {"nes", "NES", 0xE04848},     {"famicom", "FC", 0xE04848},   {"fds", "FDS", 0xE0A030},
  {"snes", "SNES", 0x9C7BEA},   {"sfc", "SFC", 0x9C7BEA},      {"snesmsu1", "MSU", 0x9C7BEA},
  {"megadrive", "MD", 0x2F7BE8}, {"genesis", "GEN", 0x2F7BE8}, {"sega32x", "32X", 0xE8C02F},
  {"segacd", "CD", 0x2F7BE8},   {"mastersystem", "SMS", 0x3AA0F0}, {"gamegear", "GG", 0x3A8FD0},
  {"n64", "N64", 0x2BB673},     {"nds", "DS", 0xA0AEC0},       {"3ds", "3DS", 0xD93A3A},
  {"psx", "PS1", 0x8090C8},     {"ps2", "PS2", 0x3D5BD9},      {"psp", "PSP", 0x4FA3D9},
  {"pspminis", "PSP", 0x4FA3D9}, {"dreamcast", "DC", 0xF08A24}, {"saturn", "SAT", 0x9090A8},
  {"gamecube", "GC", 0x7A5BD0}, {"wii", "WII", 0x4CC3E8},      {"arcade", "ARC", 0xF2C12E},
  {"mame", "MAME", 0xF2C12E},   {"fbneo", "FBN", 0xF2C12E},    {"neogeo", "NEO", 0xD0A030},
  {"pcengine", "PCE", 0xF07030}, {"pcenginecd", "PCE", 0xF07030}, {"ngp", "NGP", 0xD0A030},
  {"ngpc", "NGPC", 0xD0A030},   {"atari2600", "2600", 0xC8743A}, {"atarilynx", "LYNX", 0xE0A040},
  {"wonderswan", "WS", 0x60B0C0}, {"wonderswancolor", "WSC", 0x60B0C0}, {"virtualboy", "VB", 0xE03030},
  {"pico-8", "P8", 0xFF4D8D},   {"ports", "PORTS", 0x48C9A0},  {"scummvm", "SCUMM", 0x48C9A0},
  {"tools", "TOOLS", 0x8A8F98}, {"music", "MUSIC", 0xF06292},
};
#define LOOK_RECENTS (-2)

static RGB hsv(float h, float s, float v) {
  float c = v * s, x = c * (1 - fabsf(fmodf(h / 60, 2) - 1)), m = v - c, r = 0, g = 0, b = 0;
  if (h < 60) { r = c; g = x; } else if (h < 120) { r = x; g = c; } else if (h < 180) { g = c; b = x; }
  else if (h < 240) { g = x; b = c; } else if (h < 300) { r = x; b = c; } else { r = c; b = x; }
  return (RGB){(r + m) * 255, (g + m) * 255, (b + m) * 255};
}

/* Name of the console art file for a look: the system name, or _recent. */
static void look_key(int sys, char *out, size_t n) {
  snprintf(out, n, "%s", sys == LOOK_RECENTS ? "_recent" : sys >= 0 ? g_sys[sys].name : "");
}

static void look(int sys, RGB *c, char *tag, size_t n) {
  if (sys == LOOK_RECENTS) { *c = hex(0xF5B83D); snprintf(tag, n, "RECENT"); return; }
  if (sys < 0) { *c = hex(0x8A8F98); snprintf(tag, n, "%s", ""); return; }
  const char *name = g_sys[sys].name;
  for (size_t i = 0; i < sizeof k_looks / sizeof k_looks[0]; i++)
    if (!strcmp(k_looks[i].name, name)) { *c = hex(k_looks[i].rgb); snprintf(tag, n, "%s", k_looks[i].tag); return; }
  unsigned hsh = 5381;
  for (const char *p = name; *p; p++) hsh = hsh * 33 + (unsigned char)*p;
  *c = hsv((float)(hsh % 360), 0.55f, 0.92f);
  size_t i = 0;
  for (; name[i] && i < 5 && i + 1 < n; i++) tag[i] = (char)toupper((unsigned char)name[i]);
  tag[i] = 0;
}

/* ---------- drawing helpers ---------- */

typedef struct { int r; SDL_Texture *t; } Circle;
static Circle g_circles[16];
static int g_ncircles;

typedef struct { TTF_Font *font; char *s; SDL_Texture *t; int w, h; } TextTex;
#define TEXT_CACHE 256
static TextTex g_text[TEXT_CACHE];
static int g_text_next;

static void cache_clear(void) {
  for (int i = 0; i < TEXT_CACHE; i++) {
    if (g_text[i].t) SDL_DestroyTexture(g_text[i].t);
    free(g_text[i].s);
    memset(&g_text[i], 0, sizeof g_text[i]);
  }
  for (int i = 0; i < g_ncircles; i++) SDL_DestroyTexture(g_circles[i].t);
  g_ncircles = 0;
}

static SDL_Texture *circle_tex(int r) {
  for (int i = 0; i < g_ncircles; i++) if (g_circles[i].r == r) return g_circles[i].t;
  SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, r * 2, r * 2, 32, SDL_PIXELFORMAT_ARGB8888);
  if (!s) return NULL;
  Uint32 *px = s->pixels;
  for (int y = 0; y < r * 2; y++)
    for (int x = 0; x < r * 2; x++) {
      float dx = x + 0.5f - r, dy = y + 0.5f - r;
      float a = clampf(r - sqrtf(dx * dx + dy * dy) + 0.5f, 0, 1);
      px[y * (s->pitch / 4) + x] = ((Uint32)(a * 255) << 24) | 0xFFFFFF;
    }
  SDL_Texture *t = SDL_CreateTextureFromSurface(R, s);
  SDL_FreeSurface(s);
  SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
  if (g_ncircles == 16) { SDL_DestroyTexture(g_circles[0].t); memmove(g_circles, g_circles + 1, sizeof(Circle) * 15); g_ncircles--; }
  g_circles[g_ncircles].r = r;
  g_circles[g_ncircles].t = t;
  g_ncircles++;
  return t;
}

static void fill_round(int x, int y, int w, int h, int r, SDL_Color c) {
  if (w <= 0 || h <= 0 || c.a == 0) return;
  if (r * 2 > h) r = h / 2;
  if (r * 2 > w) r = w / 2;
  SDL_SetRenderDrawColor(R, c.r, c.g, c.b, c.a);
  SDL_Rect mid = {x + r, y, w - 2 * r, h};
  SDL_RenderFillRect(R, &mid);
  SDL_Rect l = {x, y + r, r, h - 2 * r}, rr = {x + w - r, y + r, r, h - 2 * r};
  SDL_RenderFillRect(R, &l);
  SDL_RenderFillRect(R, &rr);
  SDL_Texture *t = r > 0 ? circle_tex(r) : NULL;
  if (!t) return;
  SDL_SetTextureColorMod(t, c.r, c.g, c.b);
  SDL_SetTextureAlphaMod(t, c.a);
  SDL_Rect q[4][2] = {
    {{0, 0, r, r}, {x, y, r, r}},
    {{r, 0, r, r}, {x + w - r, y, r, r}},
    {{0, r, r, r}, {x, y + h - r, r, r}},
    {{r, r, r, r}, {x + w - r, y + h - r, r, r}},
  };
  for (int i = 0; i < 4; i++) SDL_RenderCopy(R, t, &q[i][0], &q[i][1]);
}

static void dot(int cx, int cy, int d, SDL_Color c) { fill_round(cx - d / 2, cy - d / 2, d, d, d / 2, c); }

/* Text is rendered white once and tinted when drawn. */
static TextTex *text_tex(TTF_Font *font, const char *s) {
  for (int i = 0; i < TEXT_CACHE; i++) {
    TextTex *t = &g_text[i];
    if (t->s && t->font == font && !strcmp(t->s, s)) return t;
  }
  TextTex *t = &g_text[g_text_next];
  g_text_next = (g_text_next + 1) % TEXT_CACHE;
  if (t->t) SDL_DestroyTexture(t->t);
  free(t->s);
  memset(t, 0, sizeof *t);
  SDL_Surface *surf = TTF_RenderUTF8_Blended(font, s[0] ? s : " ", (SDL_Color){255, 255, 255, 255});
  if (!surf) return NULL;
  t->t = SDL_CreateTextureFromSurface(R, surf);
  t->w = surf->w;
  t->h = surf->h;
  SDL_FreeSurface(surf);
  if (t->t) SDL_SetTextureBlendMode(t->t, SDL_BLENDMODE_BLEND);
  t->font = font;
  t->s = strdup(s);
  return t;
}

static int text_w(TTF_Font *font, const char *s) {
  int w = 0;
  TTF_SizeUTF8(font, s, &w, NULL);
  return w;
}

/* Draws s with its top-left at x,y; scale grows it around its center. Returns the width. */
static int draw_text_s(TTF_Font *font, const char *s, float x, float y, SDL_Color c, float scale) {
  TextTex *t = text_tex(font, s);
  if (!t || !t->t) return 0;
  if (c.a == 0) return t->w;
  SDL_SetTextureColorMod(t->t, c.r, c.g, c.b);
  SDL_SetTextureAlphaMod(t->t, c.a);
  float w = t->w * scale, h = t->h * scale;
  SDL_Rect d = {(int)(x + (t->w - w) / 2), (int)(y + (t->h - h) / 2), (int)w, (int)h};
  SDL_RenderCopy(R, t->t, NULL, &d);
  return t->w;
}

static int draw_text(TTF_Font *font, const char *s, float x, float y, SDL_Color c) { return draw_text_s(font, s, x, y, c, 1); }

static int text_h(TTF_Font *font) { return TTF_FontHeight(font); }

/* Shortens s with an ellipsis until it fits in maxw pixels (cached: this runs every frame). */
typedef struct { TTF_Font *font; int maxw; char s[LABEL_MAX]; char out[LABEL_MAX + 8]; } Fit;
#define FIT_CACHE 64
static Fit g_fit[FIT_CACHE];
static int g_fit_next;

static const char *fit_text(TTF_Font *font, const char *s, int maxw) {
  for (int i = 0; i < FIT_CACHE; i++)
    if (g_fit[i].font == font && g_fit[i].maxw == maxw && !strcmp(g_fit[i].s, s)) return g_fit[i].out;
  Fit *f = &g_fit[g_fit_next];
  g_fit_next = (g_fit_next + 1) % FIT_CACHE;
  f->font = font;
  f->maxw = maxw;
  snprintf(f->s, sizeof f->s, "%s", s);
  snprintf(f->out, sizeof f->out, "%s", s);
  if (text_w(font, f->out) <= maxw) return f->out;
  size_t len = strlen(f->out);
  while (len > 0) {
    do { len--; } while (len > 0 && ((unsigned char)f->out[len] & 0xC0) == 0x80);
    char tmp[LABEL_MAX + 8];
    snprintf(tmp, sizeof tmp, "%.*s\xE2\x80\xA6", (int)len, s);
    trim(tmp);
    if (text_w(font, tmp) <= maxw) { snprintf(f->out, sizeof f->out, "%s", tmp); return f->out; }
  }
  snprintf(f->out, sizeof f->out, "\xE2\x80\xA6");
  return f->out;
}

static void upper(const char *s, char *out, size_t n) {
  size_t i = 0;
  for (; s[i] && i + 1 < n; i++) out[i] = (char)toupper((unsigned char)s[i]);
  out[i] = 0;
}

/* ---------- fonts and layout ---------- */

static float g_scale;
static int g_pad, g_head_h, g_chip_h, g_row_h, g_pill_h, g_pill_px, g_bar_h, g_dot;

static const char *g_font_fallbacks[] = {
  NULL, /* cfg.font */
  "/usr/share/minlaunch/font.ttf",
  "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
  "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
};

/* Rubik in the requested weight, else the old single font. */
static TTF_Font *open_font(const char *weight, int px) {
  char p[PATH_MAX];
  snprintf(p, sizeof p, "%s/Rubik-%s.ttf", env_or("MINLAUNCH_FONT_DIR", "/usr/share/minlaunch"), weight);
  TTF_Font *f = file_exists(p) ? TTF_OpenFont(p, px) : NULL;
  g_font_fallbacks[0] = cfg.font;
  for (size_t i = 0; !f && i < sizeof g_font_fallbacks / sizeof g_font_fallbacks[0]; i++)
    if (g_font_fallbacks[i] && file_exists(g_font_fallbacks[i])) f = TTF_OpenFont(g_font_fallbacks[i], px);
  if (f) TTF_SetFontHinting(f, TTF_HINTING_LIGHT);
  return f;
}

static void layout_metrics(int w, int h) {
  int ref = w < h ? w : h;
  if (ref <= 0) ref = 1080;
  g_scale = ref / 1080.0f;
  g_pad = (int)(40 * g_scale);
  g_head_h = (int)(96 * g_scale);
  g_chip_h = (int)(60 * g_scale);
  g_row_h = (int)(96 * g_scale);
  if (g_row_h < 1) g_row_h = 1;
  g_pill_h = (int)(80 * g_scale);
  g_pill_px = (int)(30 * g_scale);
  g_bar_h = (int)(76 * g_scale);
  g_dot = (int)(18 * g_scale);
}

static int setup_metrics(int w, int h) {
  layout_metrics(w, h);
  int px = (int)(52 * g_scale);
  if (px != g_font_px) {
    cache_clear();
    memset(g_fit, 0, sizeof g_fit);
    TTF_Font **fs[] = {&f_big, &f_small, &f_head, &f_huge, &f_hero};
    for (size_t i = 0; i < sizeof fs / sizeof fs[0]; i++) if (*fs[i]) { TTF_CloseFont(*fs[i]); *fs[i] = NULL; }
    f_big = open_font("Bold", px);
    f_small = open_font("Medium", (int)(32 * g_scale));
    f_head = open_font("Black", (int)(36 * g_scale));
    f_huge = open_font("Black", (int)(420 * g_scale));
    f_hero = open_font("Black", (int)(150 * g_scale));
    g_font_px = px;
    if (!f_big || !f_small || !f_head || !f_huge || !f_hero) { fprintf(stderr, "minlaunch: no usable font found\n"); return 0; }
  }
  return 1;
}

/* Area the list rows use. */
static void list_area(int h, int *y0, int *y1) {
  *y0 = g_pad + g_head_h;
  *y1 = h - g_pad - g_bar_h - g_pad / 2;
}

static int list_rows(int h) {
  int y0, y1;
  list_area(h, &y0, &y1);
  int rows = (y1 - y0) / g_row_h;
  return rows < 1 ? 1 : rows;
}

/* ---------- background ---------- */

static SDL_Texture *g_glow;
static int g_glow_w, g_glow_h;

/* Two soft light pools, white with alpha, tinted with the accent when drawn. */
static void make_glow(int w, int h) {
  if (g_glow && g_glow_w == w && g_glow_h == h) return;
  if (g_glow) SDL_DestroyTexture(g_glow);
  g_glow = NULL;
  int gw = w / 4 > 1 ? w / 4 : 1, gh = h / 4 > 1 ? h / 4 : 1;
  SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, gw, gh, 32, SDL_PIXELFORMAT_ARGB8888);
  if (!s) return;
  unsigned seed = 1;
  for (int y = 0; y < gh; y++)
    for (int x = 0; x < gw; x++) {
      float u = (float)x / gw, v = (float)y / gh * h / w;
      float d1 = hypotf(u - 0.92f, v - 0.62f) / 0.95f, d2 = hypotf(u - 0.02f, v + 0.05f) / 0.55f;
      float a = 0.46f * powf(clampf(1 - d1, 0, 1), 2) + 0.18f * powf(clampf(1 - d2, 0, 1), 2);
      seed = seed * 1103515245u + 12345u;
      float noise = ((seed >> 16) & 255) / 255.0f - 0.5f;
      ((Uint32 *)s->pixels)[y * (s->pitch / 4) + x] = ((Uint32)clampf(a * 255 + noise, 0, 255) << 24) | 0xFFFFFF;
    }
  g_glow = SDL_CreateTextureFromSurface(R, s);
  SDL_FreeSurface(s);
  if (g_glow) SDL_SetTextureBlendMode(g_glow, SDL_BLENDMODE_BLEND);
  g_glow_w = w;
  g_glow_h = h;
}

/* ---------- battery and clock ---------- */

static int g_batt = -1, g_charging;

static void read_battery(void) {
  const char *root = env_or("MINLAUNCH_POWER_SUPPLY", "/sys/class/power_supply");
  DIR *d = opendir(root);
  g_batt = -1;
  if (!d) return;
  struct dirent *de;
  while ((de = readdir(d))) {
    if (de->d_name[0] == '.') continue;
    char p[PATH_MAX], buf[64];
    snprintf(p, sizeof p, "%s/%s/type", root, de->d_name);
    FILE *f = fopen(p, "r");
    if (!f) continue;
    int is_batt = fgets(buf, sizeof buf, f) && !strncmp(buf, "Battery", 7);
    fclose(f);
    if (!is_batt) continue;
    snprintf(p, sizeof p, "%s/%s/capacity", root, de->d_name);
    if ((f = fopen(p, "r"))) { if (fgets(buf, sizeof buf, f)) g_batt = atoi(buf); fclose(f); }
    snprintf(p, sizeof p, "%s/%s/status", root, de->d_name);
    if ((f = fopen(p, "r"))) { g_charging = fgets(buf, sizeof buf, f) && !strncmp(buf, "Charging", 8); fclose(f); }
    break;
  }
  closedir(d);
}

static void clock_text(char *out, size_t n) {
  const char *fixed = getenv("MINLAUNCH_CLOCK");
  if (fixed && *fixed) { snprintf(out, n, "%s", fixed); return; }
  time_t t = time(NULL);
  struct tm tm;
  localtime_r(&t, &tm);
  strftime(out, n, "%H:%M", &tm);
}

static const SDL_Color C_CHIP = {255, 255, 255, 22};

static int draw_battery(int right, int y) {
  if (g_batt < 0) return 0;
  char pct[16];
  snprintf(pct, sizeof pct, "%d%%", g_batt);
  int iw = (int)(44 * g_scale), ih = (int)(24 * g_scale), nub = (int)(5 * g_scale), gap = (int)(12 * g_scale);
  int tw = text_w(f_small, pct);
  int w = g_pill_px + iw + nub + gap + tw + g_pill_px;
  int x = right - w;
  fill_round(x, y, w, g_chip_h, g_chip_h / 2, C_CHIP);
  int ix = x + g_pill_px, iy = y + (g_chip_h - ih) / 2, b = (int)(3 * g_scale) + 1;
  fill_round(ix, iy, iw, ih, (int)(6 * g_scale), col(WHITE, 0.9f));
  fill_round(ix + b, iy + b, iw - 2 * b, ih - 2 * b, (int)(4 * g_scale), col(BG, 1));
  SDL_Rect n = {ix + iw, iy + ih / 3, nub, ih / 3};
  SDL_SetRenderDrawColor(R, 230, 230, 230, 255);
  SDL_RenderFillRect(R, &n);
  int fw = (iw - 4 * b) * (g_batt > 100 ? 100 : g_batt) / 100;
  RGB fc = g_charging ? hex(0x7BE07B) : g_batt <= 15 ? hex(0xEB5046) : WHITE;
  if (fw > 0) fill_round(ix + 2 * b, iy + 2 * b, fw, ih - 4 * b, (int)(2 * g_scale), col(fc, 1));
  draw_text(f_small, pct, ix + iw + nub + gap, y + (g_chip_h - text_h(f_small)) / 2.0f, col(WHITE, 1));
  return w;
}

/* ---------- hint bar ---------- */

typedef struct { const char *btn; const char *label; } Hint;

static int hint_btn_w(const Hint *h) {
  int d = g_bar_h - (int)(16 * g_scale), lw = text_w(f_small, h->btn) + (int)(24 * g_scale);
  return lw > d ? lw : d;
}

static int hints_width(const Hint *h, int n) {
  int w = (int)(8 * g_scale);
  for (int i = 0; i < n; i++) w += hint_btn_w(&h[i]) + (int)(14 * g_scale) + text_w(f_small, h[i].label) + (int)(26 * g_scale);
  return w;
}

static void draw_hints(const Hint *h, int n, int x, int y, float alpha, RGB accent) {
  if (alpha <= 0) return;
  int inset = (int)(8 * g_scale), d = g_bar_h - 2 * inset;
  SDL_Color chip = C_CHIP;
  chip.a = (Uint8)(chip.a * alpha);
  fill_round(x, y, hints_width(h, n), g_bar_h, g_bar_h / 2, chip);
  int cx = x + inset;
  for (int i = 0; i < n; i++) {
    int bw = hint_btn_w(&h[i]);
    int primary = !strcmp(h[i].btn, "A");
    fill_round(cx, y + inset, bw, d, d / 2, primary ? col(mix(accent, WHITE, 0.55f), alpha) : col(hex(0xEBEBF0), alpha));
    int tw = text_w(f_small, h[i].btn);
    draw_text(f_small, h[i].btn, cx + (bw - tw) / 2.0f, y + inset + (d - text_h(f_small)) / 2.0f, col(INK, alpha));
    cx += bw + (int)(14 * g_scale);
    cx += draw_text(f_small, h[i].label, cx, y + (g_bar_h - text_h(f_small)) / 2.0f, col(WHITE, alpha));
    cx += (int)(26 * g_scale);
  }
}

/* ---------- screens ---------- */

static List *cur(void) { return &g_stack[g_depth]; }

static void ensure_visible(List *l, int rows) {
  if (l->sel < 0) l->sel = 0;
  if (l->n && l->sel >= l->n) l->sel = l->n - 1;
  if (l->sel < l->top) l->top = l->sel;
  if (l->sel >= l->top + rows) l->top = l->sel - rows + 1;
  if (l->top > l->n - rows) l->top = l->n - rows;
  if (l->top < 0) l->top = 0;
}

static const Entry *sel_entry(void) {
  List *l = cur();
  return l->n ? &l->v[l->sel] : NULL;
}

static int entry_resume(Entry *e) {
  if (e->kind != K_ROM || is_tools(&g_sys[e->sys]) || is_builtin_shortcut(e->path)) return 0;
  if (e->resume < 0) e->resume = (signed char)can_resume(&g_sys[e->sys], e->path);
  return e->resume;
}

static int g_count[MAX_SYSTEMS];
static int g_count_ok[MAX_SYSTEMS];

static int sys_count(int sys) {
  if (!g_count_ok[sys]) {
    List tmp = {0};
    scan_dir(&tmp, sys, g_sys[sys].path);
    g_count[sys] = tmp.n;
    g_count_ok[sys] = 1;
    list_free(&tmp);
  }
  return g_count[sys];
}

/* The system whose look a list (and its selection) shows. */
static int look_sys(const List *l) {
  const Entry *e = l->n ? &l->v[l->sel] : NULL;
  if (l->ctx == K_RECENTS) return e ? e->sys : LOOK_RECENTS;
  if (l->ctx == K_SYSTEM || l->ctx == K_DIR) return l->sys;
  if (!e) return -1;
  return e->kind == K_RECENTS ? LOOK_RECENTS : e->sys;
}

/* Transitions between lists. */
static List g_ghost;          /* a list just left with B, drawn while it slides away */
static double g_tr_t0 = -1;
static int g_tr_dir;          /* +1 opened a list, -1 went back */
#define TR_MS 280.0f

/* Overlays. */
static char g_letter[8];
static double g_letter_t0 = -1;
static double g_fade_t0 = -1;  /* fade in from black */
static double g_launch_t0 = -1;
static char g_launch_title[LABEL_MAX], g_launch_sys[160];
static SDL_Rect g_pill_rect;
static RGB g_launch_acc;

static RGB g_acc = {138, 143, 152};
static int g_acc_ready;
static char g_wm[2][64], g_wm_tag[2][16]; /* art key and fallback text tag */
static RGB g_wm_c[2];
static double g_wm_t0 = -1;
static float g_resume_a;

static void header_text(const List *l, char *title, size_t n, char *sub, size_t m) {
  char up[300];
  sub[0] = 0;
  if (l->ctx == K_RECENTS) {
    snprintf(title, n, "RECENTLY PLAYED");
    snprintf(sub, m, "%d %s", l->n, l->n == 1 ? "GAME" : "GAMES");
  } else if ((l->ctx == K_SYSTEM || l->ctx == K_DIR) && l->sys >= 0) {
    const System *s = &g_sys[l->sys];
    upper(is_tools(s) ? "Tools" : s->fullname, up, sizeof up);
    if (l->ctx == K_DIR && l->path) {
      const char *b = strrchr(l->path, '/');
      char folder[200];
      upper(b ? b + 1 : l->path, folder, sizeof folder);
      snprintf(title, n, "%s  /  %s", up, folder);
    } else {
      snprintf(title, n, "%s", up);
    }
    snprintf(sub, m, "%d %s", l->n, is_tools(s) ? (l->n == 1 ? "ITEM" : "ITEMS") : (l->n == 1 ? "GAME" : "GAMES"));
  } else {
    int systems = 0;
    for (int i = 0; i < l->n; i++) systems += l->v[i].kind == K_SYSTEM && !is_tools(&g_sys[l->v[i].sys]);
    snprintf(title, n, "minlaunch");
    snprintf(sub, m, "%d %s", systems, systems == 1 ? "SYSTEM" : "SYSTEMS");
  }
}

static void draw_header(const List *l, float xoff, float alpha, int maxw) {
  if (alpha <= 0) return;
  char title[600], sub[64];
  header_text(l, title, sizeof title, sub, sizeof sub);
  int root = l->ctx != K_RECENTS && l->ctx != K_SYSTEM && l->ctx != K_DIR;
  float y = g_pad * 0.75f + (g_chip_h - text_h(f_head)) / 2.0f;
  float x = g_pad + g_pill_px * 0.5f + xoff;
  RGB tc = root ? WHITE : mix(g_acc, WHITE, 0.45f);
  int subw = text_w(f_small, sub) + (int)(28 * g_scale);
  const char *t = fit_text(f_head, title, maxw - subw);
  x += draw_text(f_head, t, x, y, col(tc, alpha));
  if (root) {
    dot((int)(x + 14 * g_scale), (int)(y + text_h(f_head) * 0.72f), (int)(13 * g_scale), col(g_acc, alpha));
    x += 22 * g_scale;
  }
  draw_text(f_small, sub, x + 22 * g_scale, y + (text_h(f_head) - text_h(f_small)) / 2.0f + 2 * g_scale, col(DIM, alpha));
}

/* Draws one list. `active` lists animate their rows in and own the selection pill. */
static void draw_list(List *l, int active, float xoff, float alpha) {
  int w, h;
  SDL_GetRendererOutputSize(R, &w, &h);
  int y0, y1;
  list_area(h, &y0, &y1);
  int rows = list_rows(h);
  ensure_visible(l, rows);
  if (alpha <= 0) return;

  if (l->sel != l->last_sel) { l->last_sel = l->sel; l->sel_t0 = g_now; }
  int root = l->ctx != K_RECENTS && l->ctx != K_SYSTEM && l->ctx != K_DIR;
  int lead = root ? g_dot + (int)(22 * g_scale) : 0;         /* room for the system dots */
  int right_w = (int)(150 * g_scale);                          /* room for counts / tags */
  int maxw = w - 2 * g_pad - 2 * g_pill_px - lead - right_w;

  /* selected label: full width, scrolls when it doesn't fit */
  const Entry *se = l->n ? &l->v[l->sel] : NULL;
  int sel_full = se ? text_w(f_big, se->label) : 0;
  int marquee = se && sel_full > maxw;
  float target_w = (se ? (marquee ? maxw : sel_full) : 0) + 2 * g_pill_px + lead;
  if (se && entry_resume((Entry *)se)) target_w += (int)(34 * g_scale);

  if (!l->a_ready || g_snap) { l->a_pos = (float)l->sel; l->a_top = (float)l->top; l->a_w = target_w; l->a_ready = 1; }
  l->a_pos = approach(l->a_pos, (float)l->sel, 55, 0.002f);
  l->a_top = approach(l->a_top, (float)l->top, 75, 0.002f);
  l->a_w = approach(l->a_w, target_w, 70, 0.5f);

  if (!l->n) {
    const char *msg = g_depth == 0 ? "No games found in /storage/roms" : "Empty folder";
    int tw = text_w(f_big, msg);
    draw_text(f_big, msg, (w - tw) / 2.0f + xoff, (y0 + y1 - text_h(f_big)) / 2.0f, col(DIM, alpha));
    return;
  }

  int yb = y0 + rows * g_row_h; /* bottom of the last whole row */
  SDL_Rect area = {0, y0 - g_row_h / 4, w, yb - y0 + g_row_h / 2};
  float enter = active && l->t_enter > 0 ? (float)(g_now - l->t_enter) : 1e9f;
  int first = (int)floorf(l->a_top) - 1, last = (int)floorf(l->a_top) + rows + 1;
  if (first < 0) first = 0;
  if (last > l->n - 1) last = l->n - 1;

  float pill_y = y0 + (l->a_pos - l->a_top) * g_row_h + (g_row_h - g_pill_h) / 2.0f;

  for (int pass = 0; pass < 2; pass++) {
    /* pass 0: rows in white; pass 1: the rows under the pill again, in ink, clipped to the pill */
    if (pass == 1) {
      SDL_Rect pill = {(int)(g_pad + xoff), (int)pill_y, (int)l->a_w, g_pill_h};
      if (active) g_pill_rect = pill;
      fill_round(pill.x, pill.y, pill.w, pill.h, g_pill_h / 2, col(mix(WHITE, g_acc, 0.16f), alpha));
      SDL_Rect clip = {pill.x + g_pill_px / 2, pill.y, pill.w - g_pill_px, pill.h}, c2;
      if (!SDL_IntersectRect(&clip, &area, &c2)) continue;
      SDL_RenderSetClipRect(R, &c2);
    } else {
      SDL_RenderSetClipRect(R, &area);
    }
    for (int i = first; i <= last; i++) {
      Entry *e = &l->v[i];
      float ry = y0 + (i - l->a_top) * g_row_h;
      if (pass == 1 && (ry + g_row_h < pill_y || ry > pill_y + g_pill_h)) continue;
      float a = alpha;
      if (ry < y0) a *= clampf(1 - (y0 - ry) / g_row_h, 0, 1);
      if (ry + g_row_h > yb) a *= clampf(1 - (ry + g_row_h - yb) / g_row_h, 0, 1);
      float xs = 0;
      if (enter < 900) {
        int k = i - l->top;
        float st = ease_out((enter - 30.0f * (k < 0 ? 0 : k)) / 320.0f);
        a *= st;
        xs = (1 - st) * 70 * g_scale;
        g_animating = 1;
      }
      if (a <= 0.003f) continue;
      float cy = ry + g_row_h / 2.0f;
      float tx = g_pad + g_pill_px + xoff + xs;
      RGB ink = pass ? INK : WHITE;
      if (root && (e->kind == K_SYSTEM || e->kind == K_RECENTS)) {
        RGB c;
        char tag[16];
        look(e->kind == K_RECENTS ? LOOK_RECENTS : e->sys, &c, tag, sizeof tag);
        dot((int)(tx + g_dot / 2.0f), (int)cy, g_dot, col(c, a));
        if (!pass) {
          char cnt[16] = "";
          if (e->kind == K_RECENTS) snprintf(cnt, sizeof cnt, "%d", g_nrecent);
          else if (!is_tools(&g_sys[e->sys])) snprintf(cnt, sizeof cnt, "%d", sys_count(e->sys));
          int cw = text_w(f_small, cnt);
          draw_text(f_small, cnt, w - g_pad - g_pill_px - cw + xoff + xs, cy - text_h(f_small) / 2.0f, col(DIM, a * 0.8f));
        }
      }
      tx += lead;
      const char *label;
      float mx = 0;
      if (i == l->sel && pass == 1 && marquee) {
        label = e->label;
        float over = (float)(sel_full - maxw), speed = 90 * g_scale, hold = 1400;
        float run = over / speed * 1000, cyc = hold + run + hold;
        float t = fmodf((float)(g_now - l->sel_t0), cyc);
        mx = t < hold ? 0 : t < hold + run ? (t - hold) / 1000 * speed : over;
        g_animating = 1;
      } else {
        label = fit_text(f_big, e->label, maxw);
      }
      int lw = draw_text(f_big, label, tx - mx, cy - text_h(f_big) / 2.0f, col(ink, a));
      if (entry_resume(e)) {
        int rx = (int)(tx + (i == l->sel && marquee ? maxw : lw) + 24 * g_scale);
        RGB rc = pass ? mix(g_acc, INK, 0.35f) : g_acc;
        dot(rx, (int)cy, (int)(14 * g_scale), col(rc, a));
      }
      if (!pass && l->ctx == K_RECENTS && e->kind == K_ROM) {
        RGB c;
        char tag[16];
        look(e->sys, &c, tag, sizeof tag);
        int cw = text_w(f_small, tag);
        draw_text(f_small, tag, w - g_pad - g_pill_px - cw + xoff + xs, cy - text_h(f_small) / 2.0f, col(mix(c, WHITE, 0.25f), a * 0.85f));
      }
    }
  }
  SDL_RenderSetClipRect(R, NULL);
}

/* ---------- console art: silhouettes from RetroArch's monochrome icons (see consoles.map) ---------- */

typedef struct { char key[64]; SDL_Surface *surf; SDL_Texture *tex; int state; } Art; /* state: 0 waiting, 1 ready, 2 none */
static Art g_art[MAX_SYSTEMS + 2];
static int g_nart, g_art_stop, g_art_px = 820;
static SDL_mutex *g_art_mx;
static SDL_Thread *g_art_th;

static SDL_Surface *art_load(const char *key) {
  char p[PATH_MAX];
  snprintf(p, sizeof p, "%s/%s.svg", env_or("MINLAUNCH_CONSOLES", "/usr/share/minlaunch/consoles"), key);
  if (!file_exists(p)) return NULL;
#if SDL_IMAGE_VERSION_ATLEAST(2, 6, 0)
  SDL_RWops *rw = SDL_RWFromFile(p, "rb");
  SDL_Surface *s = rw ? IMG_LoadSizedSVG_RW(rw, g_art_px, g_art_px) : NULL;
  if (rw) SDL_RWclose(rw);
  return s;
#else
  return IMG_Load(p);
#endif
}

/* Draws the art for the systems in the main list ahead of time, off the main thread. */
static int art_worker(void *unused) {
  (void)unused;
  for (int i = 0;; i++) {
    char key[64];
    SDL_LockMutex(g_art_mx);
    int go = !g_art_stop && i < g_nart, todo = go && g_art[i].state == 0;
    if (todo) snprintf(key, sizeof key, "%s", g_art[i].key);
    SDL_UnlockMutex(g_art_mx);
    if (!go) break;
    if (!todo) continue;
    SDL_Surface *s = art_load(key);
    SDL_LockMutex(g_art_mx);
    g_art[i].surf = s;
    g_art[i].state = s ? 1 : 2;
    SDL_UnlockMutex(g_art_mx);
  }
  return 0;
}

static void art_start(const List *root, int threaded) {
  g_art_mx = SDL_CreateMutex();
  for (int i = 0; i < root->n && g_nart < MAX_SYSTEMS + 2; i++) {
    const Entry *e = &root->v[i];
    look_key(e->kind == K_RECENTS ? LOOK_RECENTS : e->sys, g_art[g_nart].key, sizeof g_art[g_nart].key);
    g_nart++;
  }
  if (threaded) g_art_th = SDL_CreateThread(art_worker, "minlaunch-art", NULL);
  if (!g_art_th) art_worker(NULL);
}

static void art_stop(void) {
  SDL_LockMutex(g_art_mx);
  g_art_stop = 1;
  SDL_UnlockMutex(g_art_mx);
  if (g_art_th) SDL_WaitThread(g_art_th, NULL);
  for (int i = 0; i < g_nart; i++) {
    if (g_art[i].tex) SDL_DestroyTexture(g_art[i].tex);
    if (g_art[i].surf) SDL_FreeSurface(g_art[i].surf);
  }
}

/* The art texture for a key, or NULL while it loads or when there is none. */
static SDL_Texture *art_tex(const char *key) {
  if (!key[0] || !g_art_mx) return NULL;
  SDL_LockMutex(g_art_mx);
  Art *a = NULL;
  for (int i = 0; i < g_nart && !a; i++) if (!strcmp(g_art[i].key, key)) a = &g_art[i];
  if (!a && g_nart < MAX_SYSTEMS + 2) {
    SDL_UnlockMutex(g_art_mx);
    SDL_Surface *s = art_load(key);
    SDL_LockMutex(g_art_mx);
    a = &g_art[g_nart++];
    snprintf(a->key, sizeof a->key, "%s", key);
    a->surf = s;
    a->state = s ? 1 : 2;
  }
  SDL_Texture *t = NULL;
  if (a && a->state == 1) {
    if (!a->tex && a->surf) {
      a->tex = SDL_CreateTextureFromSurface(R, a->surf);
      if (a->tex) SDL_SetTextureBlendMode(a->tex, SDL_BLENDMODE_BLEND);
      SDL_FreeSurface(a->surf);
      a->surf = NULL;
    }
    t = a->tex;
  }
  int waiting = a && a->state == 0;
  SDL_UnlockMutex(g_art_mx);
  if (waiting) g_animating = 1;
  return t;
}

static void draw_watermark(int w, int h) {
  int y0, y1;
  list_area(h, &y0, &y1);
  float e = ease_out(since(g_wm_t0, 420));
  for (int k = 1; k >= 0; k--) {
    if (!g_wm[k][0] && !g_wm_tag[k][0]) continue;
    float a = k == 0 ? e : 1 - e;
    if (a <= 0) continue;
    float slide = k == 0 ? (1 - e) * 110 * g_scale : -e * 70 * g_scale;
    SDL_Texture *art = art_tex(g_wm[k]);
    if (art) {
      /* the console, large and tilted, cropped by the bottom-right corner */
      float sz = 820 * g_scale, crop = 150 * g_scale;
      SDL_Color c = col(g_wm_c[k], a * 0.17f);
      SDL_SetTextureColorMod(art, c.r, c.g, c.b);
      SDL_SetTextureAlphaMod(art, c.a);
      SDL_Rect d = {(int)(w - sz + crop + slide), (int)(h - sz + crop), (int)sz, (int)sz};
      SDL_RenderCopyEx(R, art, NULL, &d, -8, NULL, SDL_FLIP_NONE);
      continue;
    }
    if (!g_wm_tag[k][0]) continue;
    TextTex *t = text_tex(f_huge, g_wm_tag[k]);
    if (!t || !t->t) continue;
    float sc = t->w > w * 0.66f ? w * 0.66f / t->w : 1;
    float tw = t->w * sc, th = t->h * sc;
    SDL_Color c = col(g_wm_c[k], a * 0.11f);
    SDL_SetTextureColorMod(t->t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t->t, c.a);
    SDL_Rect d = {(int)(w - tw * 0.94f + slide), (int)(y1 - th * 0.80f), (int)tw, (int)th};
    SDL_RenderCopy(R, t->t, NULL, &d);
  }
}

static void draw_letter(int w, int h) {
  if (g_letter_t0 < 0) return;
  float pop = ease_out(since(g_letter_t0, 160));
  float fade = 1 - ease_in_out(since(g_letter_t0 + 450, 280));
  if (fade <= 0) { g_letter_t0 = -1; return; }
  int y0, y1;
  list_area(h, &y0, &y1);
  int box = (int)(250 * g_scale * (0.82f + 0.18f * pop));
  int x = (w - box) / 2, y = (y0 + y1 - box) / 2;
  int b = (int)(5 * g_scale);
  fill_round(x - b, y - b, box + 2 * b, box + 2 * b, box / 4 + b, col(g_acc, fade * 0.9f));
  fill_round(x, y, box, box, box / 4, col(hex(0x141419), fade));
  TextTex *t = text_tex(f_hero, g_letter);
  if (t) {
    float sc = 0.82f + 0.18f * pop;
    draw_text_s(f_hero, g_letter, (w - t->w) / 2.0f, y + box / 2.0f - t->h / 2.0f, col(mix(g_acc, WHITE, 0.4f), fade), sc);
  }
}

static void draw_launch(int w, int h) {
  if (g_launch_t0 < 0) return;
  float p = ease_in_out(since(g_launch_t0, 300));
  SDL_Rect s = g_pill_rect;
  float x = s.x * (1 - p), y = s.y * (1 - p), rw = s.w + (w - s.w) * p, rh = s.h + (h - s.h) * p;
  int r = (int)(g_pill_h / 2 * (1 - p));
  fill_round((int)x, (int)y, (int)rw, (int)rh, r, col(mix(g_launch_acc, BG, 0.15f), 1));
  float lum = 0.299f * g_launch_acc.r + 0.587f * g_launch_acc.g + 0.114f * g_launch_acc.b;
  RGB tc = lum > 165 ? INK : WHITE;
  float ta = ease_out(since(g_launch_t0 + 160, 220));
  if (ta > 0) {
    float rise = (1 - ta) * 30 * g_scale;
    const char *t = fit_text(f_hero, g_launch_title, (int)(w / 0.75f));
    TextTex *tt = text_tex(f_hero, t);
    float sc = tt && tt->w * 0.55f > w - 4 * g_pad ? (w - 4 * g_pad) / (float)tt->w : 0.55f;
    if (tt) {
      draw_text_s(f_hero, t, (w - tt->w) / 2.0f, h / 2.0f - tt->h / 2.0f + rise, col(tc, ta), sc);
      int sw = text_w(f_small, g_launch_sys);
      draw_text(f_small, g_launch_sys, (w - sw) / 2.0f, h / 2.0f - tt->h * sc / 2 - text_h(f_small) * 1.4f + rise, col(tc, ta * 0.7f));
    }
  }
  float black = ease_in_out(since(g_launch_t0 + 470, 170));
  if (black > 0) {
    SDL_SetRenderDrawColor(R, 0, 0, 0, (Uint8)(black * 255));
    SDL_RenderFillRect(R, NULL);
  }
}

static void render(void) {
  int w, h;
  SDL_GetRendererOutputSize(R, &w, &h);
  if (!setup_metrics(w, h)) return;
  g_animating = 0;
  g_dt = (float)clampf((float)(g_now - g_prev_frame), 0, 50);
  g_prev_frame = g_now;

  List *l = cur();
  int y0, y1;
  list_area(h, &y0, &y1);

  /* accent color and background tag follow the selection */
  int ls = look_sys(l);
  RGB target;
  char tag[16], key[64];
  look(ls, &target, tag, sizeof tag);
  look_key(ls, key, sizeof key);
  if (!g_acc_ready) { g_acc = target; g_acc_ready = 1; }
  g_acc.r = approach(g_acc.r, target.r, 140, 0.5f);
  g_acc.g = approach(g_acc.g, target.g, 140, 0.5f);
  g_acc.b = approach(g_acc.b, target.b, 140, 0.5f);
  if (strcmp(key, g_wm[0]) || strcmp(tag, g_wm_tag[0])) {
    memcpy(g_wm[1], g_wm[0], sizeof g_wm[0]);
    memcpy(g_wm_tag[1], g_wm_tag[0], sizeof g_wm_tag[0]);
    g_wm_c[1] = g_wm_c[0];
    snprintf(g_wm[0], sizeof g_wm[0], "%s", key);
    snprintf(g_wm_tag[0], sizeof g_wm_tag[0], "%s", tag);
    g_wm_t0 = g_now;
  }
  g_wm_c[0] = target;

  SDL_SetRenderDrawColor(R, (Uint8)BG.r, (Uint8)BG.g, (Uint8)BG.b, 255);
  SDL_RenderClear(R);
  make_glow(w, h);
  if (g_glow) {
    SDL_Color c = col(g_acc, 1);
    SDL_SetTextureColorMod(g_glow, c.r, c.g, c.b);
    SDL_RenderCopy(R, g_glow, NULL, NULL);
  }
  draw_watermark(w, h);

  /* clock and battery, top right */
  int top = (int)(g_pad * 0.75f);
  int batt_w = draw_battery(w - g_pad, top);
  char clk[16];
  clock_text(clk, sizeof clk);
  int cw = text_w(f_small, clk);
  int clock_x = w - g_pad - batt_w - (batt_w ? (int)(20 * g_scale) : 0) - cw;
  draw_text(f_small, clk, clock_x, top + (g_chip_h - text_h(f_small)) / 2.0f, col(WHITE, 0.92f));
  int head_w = clock_x - g_pad - (int)(30 * g_scale);

  /* lists, sliding when one opens or closes */
  float tr = ease_out(since(g_tr_t0, TR_MS));
  int sliding = g_tr_t0 >= 0 && tr < 1;
  float shift = w * 0.14f;
  /* the old list is gone before the new one shows, so they never overlap */
  float out_a = clampf(1 - tr * 2.4f, 0, 1), in_a = clampf((tr - 0.3f) / 0.7f, 0, 1);
  if (sliding && g_depth > 0 && g_tr_dir > 0) {
    List *from = &g_stack[g_depth - 1];
    draw_header(from, -tr * shift * 0.5f, out_a, head_w);
    draw_list(from, 0, -tr * shift, out_a);
    draw_header(l, (1 - tr) * shift * 0.5f, in_a, head_w);
    draw_list(l, 1, (1 - tr) * shift, in_a);
  } else if (sliding && g_tr_dir < 0 && g_ghost.v) {
    draw_header(&g_ghost, tr * shift * 0.5f, out_a, head_w);
    draw_list(&g_ghost, 0, tr * shift, out_a);
    draw_header(l, -(1 - tr) * shift * 0.5f, in_a, head_w);
    draw_list(l, 1, -(1 - tr) * shift, in_a);
  } else {
    if (g_ghost.v || g_ghost.path) list_free(&g_ghost);
    g_tr_t0 = -1;
    draw_header(l, 0, 1, head_w);
    draw_list(l, 1, 0, 1);
  }

  /* hint bar */
  int bar_y = h - g_pad - g_bar_h;
  Entry *e = l->n ? &l->v[l->sel] : NULL;
  Hint right[2];
  int nr = 0;
  if (g_depth > 0) right[nr++] = (Hint){"B", "BACK"};
  if (e) right[nr++] = (Hint){"A", e->kind == K_ROM || e->kind == K_ACTION ? "PLAY" : "OPEN"};
  if (e && e->kind == K_ACTION) right[nr - 1].label = "RUN";
  if (e && e->kind == K_ROM && (is_tools(&g_sys[e->sys]) || is_builtin_shortcut(e->path))) right[nr - 1].label = "RUN";
  if (nr) draw_hints(right, nr, w - g_pad - hints_width(right, nr), bar_y, 1, g_acc);
  g_resume_a = approach(g_resume_a, e && entry_resume(e) ? 1.0f : 0.0f, 60, 0.01f);
  Hint left[1] = {{"X", "RESUME"}};
  draw_hints(left, 1, (int)(g_pad - (1 - g_resume_a) * 30 * g_scale), bar_y, g_resume_a, g_acc);

  if (g_toast[0] && g_now < g_toast_until) {
    const char *t = fit_text(f_small, g_toast, w - 4 * g_pad);
    int tw = text_w(f_small, t) + 2 * g_pill_px, ty = bar_y - g_bar_h - g_pad / 2;
    fill_round((w - tw) / 2, ty, tw, g_bar_h, g_bar_h / 2, (SDL_Color){120, 36, 36, 255});
    draw_text(f_small, t, (w - tw) / 2.0f + g_pill_px, ty + (g_bar_h - text_h(f_small)) / 2.0f, col(WHITE, 1));
  } else {
    g_toast[0] = 0;
  }

  draw_letter(w, h);
  draw_launch(w, h);
  float fade = since(g_fade_t0, 380);
  if (fade < 1) {
    SDL_SetRenderDrawColor(R, 0, 0, 0, (Uint8)((1 - ease_out(fade)) * 255));
    SDL_RenderFillRect(R, NULL);
  }
  g_snap = 0;
}

/* ---------- navigation ---------- */

static void push_list(Kind ctx, int sys, const char *path) {
  if (g_depth + 1 >= MAX_DEPTH) return;
  g_depth++;
  List *l = &g_stack[g_depth];
  memset(l, 0, sizeof *l);
  l->ctx = ctx;
  l->sys = sys;
  l->path = path ? strdup(path) : NULL;
  l->t_enter = g_now;
  if (g_depth > 0) { g_tr_t0 = g_now; g_tr_dir = 1; }
}

static void pop_list(void) {
  if (g_depth <= 0) return;
  list_free(&g_ghost);
  g_ghost = g_stack[g_depth];
  memset(&g_stack[g_depth], 0, sizeof g_stack[g_depth]);
  g_depth--;
  g_tr_t0 = g_now;
  g_tr_dir = -1;
}

static void fill_recents(List *l) {
  for (int i = 0; i < g_nrecent; i++) {
    System *s = find_sys(g_recent[i].sys);
    if (!s || !file_exists(g_recent[i].path)) continue;
    const char *p = g_recent[i].path;
    const char *b = strrchr(p, '/');
    char label[LABEL_MAX];
    clean_name(b ? b + 1 : p, 1, label, sizeof label);
    list_add(l, K_ROM, (int)(s - g_sys), label, p);
  }
}

static int cmp_sys(const void *a, const void *b) {
  const System *x = &g_sys[*(const int *)a], *y = &g_sys[*(const int *)b];
  return strcasecmp(x->fullname, y->fullname);
}

static void fill_root(List *l) {
  if (g_nrecent) list_add(l, K_RECENTS, -1, "Recently Played", NULL);
  int order[MAX_SYSTEMS], n = 0, tools = -1;
  for (int i = 0; i < g_nsys; i++) {
    if (is_tools(&g_sys[i])) { tools = i; continue; }
    if (g_sys[i].has_content) order[n++] = i;
  }
  qsort(order, (size_t)n, sizeof order[0], cmp_sys);
  for (int i = 0; i < n; i++) list_add(l, K_SYSTEM, order[i], g_sys[order[i]].fullname, g_sys[order[i]].path);
  if (tools >= 0) list_add(l, K_SYSTEM, tools, "Tools", g_sys[tools].path);
}

static void add_builtin_shortcuts(List *l) {
  for (int i = 0; i < g_nsys; i++) {
    if (!g_sys[i].shortcuts_only) continue;
    DIR *d = opendir(g_sys[i].path);
    if (!d) continue;
    struct dirent *de;
    while ((de = readdir(d))) {
      char p[PATH_MAX], label[LABEL_MAX];
      snprintf(p, sizeof p, "%s/%s", g_sys[i].path, de->d_name);
      if (de->d_name[0] == '.' || !ext_match(&g_sys[i], de->d_name) || !is_builtin_shortcut(p)) continue;
      strip_ext(de->d_name, label, sizeof label);
      list_add(l, K_ROM, i, label, p);
    }
    closedir(d);
  }
}

static void fill_list(List *l) {
  switch (l->ctx) {
    case K_RECENTS: fill_recents(l); break;
    case K_SYSTEM:
    case K_DIR:
      if (l->sys >= 0) scan_dir(l, l->sys, l->path);
      if (l->sys >= 0 && is_tools(&g_sys[l->sys]) && l->ctx == K_SYSTEM) {
        add_builtin_shortcuts(l);
        qsort(l->v, (size_t)l->n, sizeof(Entry), cmp_label);
      }
      if (l->sys >= 0 && is_tools(&g_sys[l->sys]) && cfg.switch_cmd[0])
        list_add(l, K_ACTION, l->sys, "Switch to EmulationStation", cfg.switch_cmd);
      break;
    default: fill_root(l); break;
  }
}

static void refresh(List *l) {
  char keep[LABEL_MAX] = "";
  if (l->n && l->sel < l->n) snprintf(keep, sizeof keep, "%s", l->v[l->sel].label);
  int sel = l->sel, top = l->top;
  for (int i = 0; i < l->n; i++) free(l->v[i].path);
  l->n = 0;
  fill_list(l);
  l->sel = sel;
  l->top = top;
  for (int i = 0; i < l->n; i++)
    if (!strcmp(l->v[i].label, keep)) { l->sel = i; break; }
}

static void scan_systems(void) {
  for (int i = 0; i < g_nsys; i++) {
    System *s = &g_sys[i];
    s->has_content = has_content(s, s->path, 2);
    s->shortcuts_only = 0;
    if (s->has_content || is_tools(s)) continue;
    DIR *d = opendir(s->path);
    if (!d) continue;
    struct dirent *de;
    while ((de = readdir(d))) {
      char p[PATH_MAX];
      snprintf(p, sizeof p, "%s/%s", s->path, de->d_name);
      if (de->d_name[0] != '.' && ext_match(s, de->d_name) && is_builtin_shortcut(p)) s->shortcuts_only = 1;
    }
    closedir(d);
  }
}

static char letter_of(const char *s) {
  unsigned char c = (unsigned char)toupper((unsigned char)s[0]);
  return isalpha(c) ? (char)c : '#';
}

static void jump_letter(List *l, int dir) {
  if (!l->n) return;
  char c = letter_of(l->v[l->sel].label);
  if (dir > 0) {
    for (int i = l->sel + 1; i < l->n; i++)
      if (letter_of(l->v[i].label) != c) { l->sel = i; return; }
    l->sel = l->n - 1;
  } else {
    int start = l->sel;
    while (start > 0 && letter_of(l->v[start - 1].label) == c) start--;
    if (start != l->sel) { l->sel = start; return; }
    if (start == 0) return;
    char pc = letter_of(l->v[start - 1].label);
    int i = start - 1;
    while (i > 0 && letter_of(l->v[i - 1].label) == pc) i--;
    l->sel = i;
  }
}

/* ---------- frames: on screen, or written out with --record ---------- */

static int g_script, g_vsync, g_fps = 60;
static FILE *g_rec;
static int g_rec_on;
static long g_frames;

static void frame_out(void) {
  if (!g_rec || !g_rec_on || !g_shot_surface) return;
  SDL_Surface *s = g_shot_surface;
  for (int y = 0; y < s->h; y++) fwrite((Uint8 *)s->pixels + y * s->pitch, 4, (size_t)s->w, g_rec);
  g_frames++;
}

/* Lets animations run for ms: draws frames on screen, or records them in --script mode. */
static void play_for(double ms) {
  if (g_script) {
    double step = 1000.0 / g_fps;
    for (double t = step; t <= ms + 0.01; t += step) {
      g_now += step;
      if (g_rec_on) { render(); frame_out(); }
    }
    return;
  }
  Uint32 end = SDL_GetTicks() + (Uint32)ms;
  while (!g_term && SDL_GetTicks() < end) {
    g_now = SDL_GetTicks();
    render();
    SDL_RenderPresent(R);
    if (!g_vsync) SDL_Delay(8);
  }
}

/* Every animation jumps to its end. */
static void settle(void) {
  g_now += 5000;
  g_snap = 1;
}

static Uint32 g_ignore_until;

static void after_game(void) {
  SDL_PumpEvents();
  SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
  g_ignore_until = SDL_GetTicks() + 300;
  load_recents();
  refresh(&g_stack[0]);
  if (cur()->ctx == K_RECENTS) { refresh(cur()); cur()->sel = 0; }
  for (int d = 0; d <= g_depth; d++)
    for (int i = 0; i < g_stack[d].n; i++) g_stack[d].v[i].resume = -1;
  read_battery();
  g_launch_t0 = -1;
  g_fade_t0 = g_now;
  g_dirty = 1;
}

static void launch_anim(int sysi, const char *rom) {
  if (!R) return;
  const char *b = strrchr(rom, '/');
  clean_name(b ? b + 1 : rom, 1, g_launch_title, sizeof g_launch_title);
  upper(g_sys[sysi].fullname, g_launch_sys, sizeof g_launch_sys);
  char tag[16];
  look(sysi, &g_launch_acc, tag, sizeof tag);
  g_launch_t0 = g_now;
  play_for(660);
}

static void press(Btn b) {
  List *l = cur();
  int w = 1920, h = 1080;
  if (R) SDL_GetRendererOutputSize(R, &w, &h);
  layout_metrics(w, h);
  int rows = list_rows(h);
  const Entry *e = sel_entry();
  switch (b) {
    case B_UP: if (l->n) l->sel = l->sel > 0 ? l->sel - 1 : l->n - 1; break;
    case B_DOWN: if (l->n) l->sel = l->sel < l->n - 1 ? l->sel + 1 : 0; break;
    case B_LEFT: l->sel -= rows; if (l->sel < 0) l->sel = 0; break;
    case B_RIGHT: l->sel += rows; if (l->sel >= l->n) l->sel = l->n - 1; break;
    case B_L1:
    case B_R1:
      if (!l->n) break;
      jump_letter(l, b == B_R1 ? 1 : -1);
      g_letter[0] = letter_of(l->v[l->sel].label);
      g_letter[1] = 0;
      g_letter_t0 = g_now;
      break;
    case B_B: pop_list(); break;
    case B_A:
      if (!e) break;
      if (e->kind == K_SYSTEM || e->kind == K_DIR) {
        int sys = e->sys;
        char *p = strdup(e->path);
        push_list(e->kind, sys, p);
        free(p);
        fill_list(cur());
      } else if (e->kind == K_RECENTS) {
        push_list(K_RECENTS, -1, NULL);
        fill_list(cur());
      } else if (e->kind == K_ROM) {
        char *p = strdup(e->path);
        launch(e->sys, p, 0);
        free(p);
        after_game();
      } else if (e->kind == K_ACTION) {
        if (cfg.dry_run) printf("ACTION %s\n", e->path);
        else run_shell(e->path);
        after_game();
      }
      break;
    case B_X:
      if (e && e->kind == K_ROM && can_resume(&g_sys[e->sys], e->path)) {
        char *p = strdup(e->path);
        launch(e->sys, p, 1);
        free(p);
        after_game();
      }
      break;
    default: break;
  }
  g_dirty = 1;
}

/* A game that was still running at power-off resumes on the next boot. */
static void auto_resume(void) {
  char last[PATH_MAX];
  path_in_home("last.txt", last, sizeof last);
  char *txt = read_file(last, NULL);
  if (!txt) return;
  txt[strcspn(txt, "\r\n")] = 0;
  char *tab = strchr(txt, '\t');
  if (tab) {
    *tab = 0;
    System *s = find_sys(txt);
    if (s && file_exists(tab + 1)) {
      char *p = strdup(tab + 1);
      launch((int)(s - g_sys), p, can_resume(s, p));
      free(p);
      after_game();
    } else {
      unlink(last);
    }
  }
  free(txt);
}

/* ---------- controllers ---------- */

static void load_mappings(void) {
  const char *paths[] = {getenv("SDL_GAMECONTROLLERCONFIG_FILE"),
                         "/storage/.config/SDL-GameControllerDB/gamecontrollerdb.txt",
                         "/usr/config/SDL-GameControllerDB/gamecontrollerdb.txt"};
  for (size_t i = 0; i < sizeof paths / sizeof paths[0]; i++)
    if (paths[i] && file_exists(paths[i])) SDL_GameControllerAddMappingsFromFile(paths[i]);
}

static void open_pad(int idx) {
  if (SDL_IsGameController(idx)) SDL_GameControllerOpen(idx);
  else SDL_JoystickOpen(idx);
}

/* ---------- main ---------- */

static void save_shot(const char *path) {
  if (!g_rec_on) settle();
  render();
  if (g_shot_surface) SDL_SaveBMP(g_shot_surface, path);
  printf("SHOT %s\n", path);
  fflush(stdout);
}

static void usage(void) {
  fprintf(stderr,
          "usage: minlaunch [--version] [--dry-run] [--size WxH --script steps [--record FILE [--fps N]]]\n"
          "  --script takes comma-separated steps: up,down,left,right,a,b,x,y,l1,r1,shot:FILE.bmp\n"
          "  and renders off-screen (for testing without a display).\n"
          "  --record writes raw BGRA frames to FILE from the step 'rec' on; 'wait:MS' lets time pass,\n"
          "  'settle' ends all animations, 'return' fades in as after a game, 'mark:NAME' prints the frame count.\n");
}

int main(int argc, char **argv) {
  cfg.es_systems = env_or("MINLAUNCH_ES_SYSTEMS", "/storage/.config/emulationstation/es_systems.cfg");
  cfg.home = env_or("MINLAUNCH_HOME", "/storage/.config/minlaunch");
  cfg.system_cfg = env_or("MINLAUNCH_SYSTEM_CFG", "/storage/.config/system/configs/system.cfg");
  cfg.defaults = env_or("MINLAUNCH_DEFAULTS", "/usr/share/minlaunch/defaults.cfg");
  cfg.savestates = env_or("MINLAUNCH_SAVESTATES", "/storage/roms/savestates");
  cfg.font = env_or("MINLAUNCH_FONT", NULL);
  cfg.ra_tmp = env_or("MINLAUNCH_RA_TMP", "/tmp/minlaunch-ra.cfg");
  cfg.switch_cmd = env_or("MINLAUNCH_SWITCH_CMD", "/usr/bin/minlaunch-switch emulationstation");
  cfg.confirm_east = strcasecmp(env_or("MINLAUNCH_CONFIRM", "east"), "south") != 0;
  static char ov_user[PATH_MAX];
  snprintf(ov_user, sizeof ov_user, "%s/retroarch-overrides.cfg", cfg.home);
  cfg.ra_overrides = file_exists(ov_user) ? ov_user : env_or("MINLAUNCH_RA_OVERRIDES", "/usr/share/minlaunch/retroarch-overrides.cfg");

  const char *script = NULL, *record = NULL;
  int sw = 1920, sh = 1080;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--version")) { puts("minlaunch " MINLAUNCH_VERSION); return 0; }
    else if (!strcmp(argv[i], "--dry-run")) cfg.dry_run = 1;
    else if (!strcmp(argv[i], "--script") && i + 1 < argc) script = argv[++i];
    else if (!strcmp(argv[i], "--size") && i + 1 < argc) sscanf(argv[++i], "%dx%d", &sw, &sh);
    else if (!strcmp(argv[i], "--record") && i + 1 < argc) record = argv[++i];
    else if (!strcmp(argv[i], "--fps") && i + 1 < argc) { g_fps = atoi(argv[++i]); if (g_fps <= 0) g_fps = 60; }
    else { usage(); return 2; }
  }
  if (script) cfg.dry_run = 1;
  g_script = script != NULL;
  if (record && script && !(g_rec = fopen(record, "wb"))) { perror(record); return 1; }

  struct sigaction sa = {0};
  sa.sa_handler = on_term;
  sigaction(SIGTERM, &sa, NULL);
  sigaction(SIGINT, &sa, NULL);
  SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

  Uint32 flags = SDL_INIT_EVENTS | (script ? 0 : SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK);
  if (SDL_Init(flags) != 0 || TTF_Init() != 0) {
    fprintf(stderr, "minlaunch: SDL init failed: %s\n", SDL_GetError());
    return 1;
  }

  if (script) {
    g_shot_surface = SDL_CreateRGBSurfaceWithFormat(0, sw, sh, 32, SDL_PIXELFORMAT_ARGB8888);
    R = SDL_CreateSoftwareRenderer(g_shot_surface);
  } else {
    W = SDL_CreateWindow("minlaunch", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1280, 720,
                         SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI);
    if (W) R = SDL_CreateRenderer(W, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_RendererInfo ri;
    if (R && SDL_GetRendererInfo(R, &ri) == 0) g_vsync = (ri.flags & SDL_RENDERER_PRESENTVSYNC) != 0;
    if (W && !R) R = SDL_CreateRenderer(W, -1, SDL_RENDERER_SOFTWARE);
    SDL_ShowCursor(SDL_DISABLE);
    load_mappings();
  }
  if (!R) {
    fprintf(stderr, "minlaunch: no renderer: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);

  mkdirs(cfg.home);
  load_systems();
  scan_systems();
  load_recents();
  read_battery();
  g_now = script ? 1000 : SDL_GetTicks();
  g_prev_frame = g_now;
  g_fade_t0 = g_now;
  push_list((Kind)-1, -1, NULL);
  fill_list(cur());
  {
    int ow = sw, oh = sh;
    SDL_GetRendererOutputSize(R, &ow, &oh);
    g_art_px = (int)(820.0f * (ow < oh ? ow : oh) / 1080.0f);
    art_start(cur(), !script);
  }

  if (script) {
    char *steps = strdup(script);
    char *sp = NULL;
    for (char *t = strtok_r(steps, ",", &sp); t && !g_term; t = strtok_r(NULL, ",", &sp)) {
      if (!strncmp(t, "shot:", 5)) save_shot(t + 5);
      else if (!strncmp(t, "wait:", 5)) play_for(atof(t + 5));
      else if (!strncmp(t, "mark:", 5)) printf("MARK %s %ld\n", t + 5, g_frames);
      else if (!strcmp(t, "rec")) { g_rec_on = 1; g_prev_frame = g_now; }
      else if (!strcmp(t, "settle")) settle();
      else if (!strcmp(t, "return")) { g_fade_t0 = g_now; cur()->t_enter = 0; g_stack[0].t_enter = 0; }
      else if (from_name(t) != B_NONE) press(from_name(t));
      else fprintf(stderr, "minlaunch: unknown step '%s'\n", t);
    }
    free(steps);
    if (g_rec) { printf("FRAMES %ld\n", g_frames); fclose(g_rec); }
    art_stop();
    return 0;
  }

  auto_resume();

  Btn held = B_NONE;
  Uint32 held_next = 0;
  Uint32 batt_next = SDL_GetTicks() + 30000;
  while (!g_term) {
    SDL_Event ev;
    Uint32 now = SDL_GetTicks();
    int timeout = held != B_NONE ? (int)(held_next > now ? held_next - now : 0) : 1000;
    if (g_toast[0]) timeout = timeout > 250 ? 250 : timeout;
    if (g_animating) timeout = 0;
    if (SDL_WaitEventTimeout(&ev, timeout)) {
      g_now = SDL_GetTicks();
      do {
        Btn b = B_NONE;
        int down = 0;
        switch (ev.type) {
          case SDL_QUIT: g_term = 1; break;
          case SDL_CONTROLLERDEVICEADDED:
          case SDL_JOYDEVICEADDED:
            if (ev.type == SDL_JOYDEVICEADDED && SDL_IsGameController(ev.jdevice.which)) break;
            open_pad(ev.type == SDL_JOYDEVICEADDED ? ev.jdevice.which : ev.cdevice.which);
            break;
          case SDL_CONTROLLERBUTTONDOWN: b = from_controller(ev.cbutton.button); down = 1; break;
          case SDL_CONTROLLERBUTTONUP: if (from_controller(ev.cbutton.button) == held) held = B_NONE; break;
          case SDL_JOYHATMOTION:
            if (SDL_GameControllerFromInstanceID(ev.jhat.which)) break;
            held = B_NONE;
            if (ev.jhat.value & SDL_HAT_UP) b = B_UP;
            else if (ev.jhat.value & SDL_HAT_DOWN) b = B_DOWN;
            else if (ev.jhat.value & SDL_HAT_LEFT) b = B_LEFT;
            else if (ev.jhat.value & SDL_HAT_RIGHT) b = B_RIGHT;
            down = b != B_NONE;
            break;
          case SDL_JOYBUTTONDOWN: {
            if (SDL_GameControllerFromInstanceID(ev.jbutton.which)) break;
            static const Btn raw[] = {B_A, B_B, B_X, B_Y, B_L1, B_R1, B_SELECT, B_START};
            if (ev.jbutton.button < sizeof raw / sizeof raw[0]) { b = raw[ev.jbutton.button]; down = 1; }
            break;
          }
          case SDL_KEYDOWN:
            if (!ev.key.repeat) { b = from_key(ev.key.keysym.sym); down = 1; }
            else { Btn r = from_key(ev.key.keysym.sym); if (r >= B_UP && r <= B_RIGHT) { b = r; down = 1; } }
            break;
          case SDL_WINDOWEVENT: g_dirty = 1; break;
          default: break;
        }
        if (down && b != B_NONE && SDL_GetTicks() >= g_ignore_until) {
          press(b);
          if (b >= B_UP && b <= B_RIGHT && ev.type != SDL_KEYDOWN) { held = b; held_next = SDL_GetTicks() + 320; }
        }
      } while (!g_term && SDL_PollEvent(&ev));
    }
    now = SDL_GetTicks();
    g_now = now;
    if (held != B_NONE && now >= held_next) { press(held); held_next = now + 55; }
    if (now >= batt_next) {
      int before = g_batt, ch = g_charging;
      read_battery();
      if (before != g_batt || ch != g_charging) g_dirty = 1;
      batt_next = now + 30000;
    }
    if (g_toast[0] && now >= g_toast_until) g_dirty = 1;
    static char shown_clock[16];
    char clk[16];
    clock_text(clk, sizeof clk);
    if (strcmp(clk, shown_clock)) { snprintf(shown_clock, sizeof shown_clock, "%s", clk); g_dirty = 1; }
    g_now = SDL_GetTicks();
    if (g_dirty || g_animating) {
      if (!g_vsync && !g_dirty) SDL_Delay(8);
      render();
      SDL_RenderPresent(R);
      g_dirty = 0;
    }
  }

  art_stop();
  cache_clear();
  TTF_Quit();
  SDL_Quit();
  return 0;
}
