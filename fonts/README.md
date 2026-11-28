# Fonts

`Rubik-Medium.ttf`, `Rubik-Bold.ttf` and `Rubik-Black.ttf` are static instances of
[Rubik](https://github.com/googlefonts/rubik) by The Rubik Project Authors, licensed under the
SIL Open Font License 1.1 ([OFL.txt](OFL.txt)). Rubik declares no Reserved Font Name.

They were made from `ofl/rubik/Rubik[wght].ttf` in [google/fonts](https://github.com/google/fonts) with fontTools,
because SDL_ttf cannot pick a weight from a variable font:

```bash
python3 -m fontTools.varLib.instancer 'Rubik[wght].ttf' wght=500 -o Rubik-Medium.ttf
python3 -m fontTools.varLib.instancer 'Rubik[wght].ttf' wght=700 -o Rubik-Bold.ttf
python3 -m fontTools.varLib.instancer 'Rubik[wght].ttf' wght=900 -o Rubik-Black.ttf
```

No glyphs were changed. The fonts may be used, changed and redistributed under the OFL, but not sold on their own.
