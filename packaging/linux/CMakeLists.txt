# Install rules for Linux: `cmake --install` lays out a freedesktop-style tree
# (bin/, share/applications, share/icons, share/doc) under the install prefix.
# packaging/linux/build-appimage.sh installs into an AppDir and packs that.

include(GNUInstallDirs)

install(TARGETS familiar RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES familiar.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
foreach(size IN LISTS FAMILIAR_ICON_SIZES)
    install(FILES ${PROJECT_SOURCE_DIR}/src/ui/icons/familiar-${size}.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
            RENAME familiar.png)
endforeach()
install(FILES
        ${PROJECT_SOURCE_DIR}/LICENSE
        ${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md
        licenses/LGPL-3.0.txt
        licenses/GPL-3.0.txt
        licenses/ICU-73.txt
        DESTINATION ${CMAKE_INSTALL_DOCDIR})
