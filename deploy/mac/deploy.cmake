# SPDX-FileCopyrightText: (C) 2024 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-License-Identifier: MIT

# HACK This is set when the files is included so its the real path
# calling CMAKE_CURRENT_LIST_DIR after include would return the wrong scope var
set(MY_DIR ${CMAKE_CURRENT_LIST_DIR})
set(OSX_BUNDLE ${BUILD_OSX_BUNDLE})

set(OS_STRING "macos-${BUILD_ARCHITECTURE}")

if (OSX_BUNDLE)
  set(_codesign_identity "-")
  # the hardened runtime only loads libraries signed by the same team: with an ad-hoc signature
  # (no team) macOS then refuses the bundled Qt frameworks, so unsigned builds go without it
  set(_codesign_flags "")
  if (APPLE_CODESIGN_DEV)
    set(_codesign_identity "${APPLE_CODESIGN_DEV}")
    set(_codesign_flags "-hardened-runtime -timestamp")
  endif()
  # the core is a second executable in the bundle: macdeployqt only fixes the libraries of the ones
  # it is told about, so a Qt from elsewhere (such as Homebrew's) would stay linked by absolute path
  install(CODE "execute_process(COMMAND
    ${DEPLOYQT}
    \"\${CMAKE_INSTALL_PREFIX}/${DESKFLOW_APP_NAME}.app\"
    \"-executable=\${CMAKE_INSTALL_PREFIX}/${DESKFLOW_APP_NAME}.app/Contents/MacOS/deskflow-core\"
    ${_codesign_flags} \"-codesign=${_codesign_identity}\"
  )")
  set(CPACK_PACKAGE_ICON "${MY_DIR}/dmg-volume.icns")
  set(CPACK_DMG_BACKGROUND_IMAGE "${MY_DIR}/dmg-background.tiff")
  set(CPACK_DMG_DS_STORE_SETUP_SCRIPT "${MY_DIR}/generate_ds_store.applescript")
  set(CPACK_DMG_VOLUME_NAME "${DESKFLOW_APP_NAME}")
  set(CPACK_DMG_SLA_USE_RESOURCE_FILE_LICENSE ON)
  set(CPACK_GENERATOR "DragNDrop")
endif()
