# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 minlaunch contributors (https://github.com/BuechlerA/minlaunch)

PKG_NAME="minlaunch"
PKG_VERSION="52fee572149a5a0e5ad9a20b56464c604d45cce7"
PKG_SHA256="f1fc02f8ffab473774f1cfaf545ed2a6403f5cda9e4c8cdf80104e6edc9456fe"
PKG_LICENSE="GPL-2.0-or-later"
PKG_SITE="https://github.com/BuechlerA/minlaunch"
PKG_URL="${PKG_SITE}/archive/${PKG_VERSION}.tar.gz"
PKG_DEPENDS_TARGET="toolchain SDL2 SDL2_image SDL2_ttf dejavu retroarch-assets"
PKG_LONGDESC="Minimal game launcher: text lists with animation, quick resume, small in-game menu."
PKG_TOOLCHAIN="make"
PKG_MAKE_OPTS_TARGET="-C src"

makeinstall_target() {
  mkdir -p ${INSTALL}/usr/bin
    cp -a ${PKG_BUILD}/src/minlaunch ${INSTALL}/usr/bin
    cp -a ${PKG_BUILD}/scripts/start_minlaunch.sh ${INSTALL}/usr/bin
    cp -a ${PKG_BUILD}/scripts/minlaunch-switch ${INSTALL}/usr/bin
    chmod 0755 ${INSTALL}/usr/bin/start_minlaunch.sh ${INSTALL}/usr/bin/minlaunch-switch

  mkdir -p ${INSTALL}/usr/share/minlaunch
    cp -a ${PKG_BUILD}/config/retroarch-overrides.cfg ${INSTALL}/usr/share/minlaunch
    cp -a ${PKG_BUILD}/config/defaults.cfg ${INSTALL}/usr/share/minlaunch
    cp -a ${PKG_BUILD}/fonts/Rubik-*.ttf ${INSTALL}/usr/share/minlaunch
    cp -a ${PKG_BUILD}/fonts/OFL.txt ${INSTALL}/usr/share/minlaunch/Rubik-OFL.txt
    cp -a $(get_build_dir dejavu)/ttf/DejaVuSans-Bold.ttf ${INSTALL}/usr/share/minlaunch/font.ttf
    python3 ${PKG_BUILD}/scripts/make-consoles ${PKG_BUILD}/config/consoles.map \
      $(get_build_dir retroarch-assets)/src/xmb/monochrome ${INSTALL}/usr/share/minlaunch/consoles
    cp -a $(get_build_dir retroarch-assets)/COPYING ${INSTALL}/usr/share/minlaunch/consoles/LICENSE-CC-BY-4.0.txt

  mkdir -p ${INSTALL}/usr/config/modules
    cp -a "${PKG_BUILD}/scripts/Switch to Minimal UI.sh" ${INSTALL}/usr/config/modules
    chmod 0755 "${INSTALL}/usr/config/modules/Switch to Minimal UI.sh"
}
