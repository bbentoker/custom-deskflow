# SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
# SPDX-License-Identifier: MIT

# Custom Deskflow: small helper the core runs as the logged-in user (Windows only). The core may run
# as the system, which Windows keeps from seeing copied files and from dragging into Explorer.
if(WIN32)
  set(target ${CMAKE_PROJECT_NAME}-user-helper)
  add_executable(${target} deskflow-user-helper.cpp)
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(${target} ole32 shell32 user32)
  install(TARGETS ${target} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
