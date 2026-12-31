# SPDX-License-Identifier: GPL-3.0-or-later

add_library(klappe-overlay MODULE overlay.cpp overlaydata.h)
set_target_properties(klappe-overlay PROPERTIES PREFIX "" LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
target_include_directories(klappe-overlay PRIVATE ${GSR_INCLUDE_DIR} ${GLES_INCLUDE_DIR})
target_link_libraries(klappe-overlay PRIVATE ${CMAKE_DL_LIBS})
install(TARGETS klappe-overlay DESTINATION ${KDE_INSTALL_LIBDIR}/klappe)
