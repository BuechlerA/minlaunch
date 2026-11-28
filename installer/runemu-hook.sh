    ### minlaunch passes its own RetroArch settings (resume, trimmed menu); they win over setsettings
    if [ -n "${MINLAUNCH_RA_APPEND}" ] && [ -f "${MINLAUNCH_RA_APPEND}" ]; then
      while IFS='=' read -r MLKEY _; do
        MLKEY="${MLKEY//[[:space:]]/}"
        [ -z "${MLKEY}" ] || [ "${MLKEY:0:1}" = "#" ] && continue
        sed -i "/^${MLKEY}[[:space:]]*=/d" "${RETROARCH_APPEND_CONFIG}"
      done <"${MINLAUNCH_RA_APPEND}"
      grep -v '^[[:space:]]*#' "${MINLAUNCH_RA_APPEND}" >>"${RETROARCH_APPEND_CONFIG}"
    fi

