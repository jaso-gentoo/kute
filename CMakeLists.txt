
cmake_minimum_required(VERSION 3.20)
project(kute VERSION 1.0.0 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    if(NOT MINGW)
        include(CheckIPOSupported)
        check_ipo_supported(RESULT IPO_OK OUTPUT IPO_ERR)
        if(IPO_OK)
            set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
            message(STATUS "LTO: enabled")
        endif()
    endif()

    if(MSVC)
        add_compile_options(/O2)
        add_link_options(/OPT:REF /OPT:ICF)
    else()
        add_compile_options(-ffunction-sections -fdata-sections)
        if(WIN32)
            add_link_options(-Wl,--gc-sections -Wl,-O1 -Wl,-s)
        else()
            add_link_options(-Wl,--gc-sections -Wl,-O1 -Wl,--as-needed)
        endif()
    endif()
endif()

set(QT_COMPONENTS Core Gui Qml Quick QuickControls2 Multimedia Network)

if(UNIX AND NOT APPLE AND NOT ANDROID)
    list(APPEND QT_COMPONENTS DBus)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS ${QT_COMPONENTS})

if(ANDROID)
    include(FetchContent)

    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_BINDINGS OFF CACHE BOOL "" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        android_openssl
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        URL https://github.com/KDAB/android_openssl/archive/refs/heads/master.zip
    )

    FetchContent_Declare(
        taglib
        GIT_REPOSITORY https://github.com/taglib/taglib.git
        GIT_TAG v2.3.2
        GIT_SHALLOW TRUE
        GIT_SUBMODULES_RECURSE TRUE
    )

    FetchContent_MakeAvailable(android_openssl)
    FetchContent_MakeAvailable(taglib)

    include("${android_openssl_SOURCE_DIR}/android_openssl.cmake")

    set(TAGLIB_LINK tag)

    get_target_property(TAGLIB_PUBLIC_HEADERS tag PUBLIC_HEADER)

    set(TAGLIB_ANDROID_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/taglib-include")
    file(MAKE_DIRECTORY "${TAGLIB_ANDROID_INCLUDE_DIR}/taglib")

    foreach(TAGLIB_HEADER IN LISTS TAGLIB_PUBLIC_HEADERS)
        get_filename_component(TAGLIB_HEADER_NAME "${TAGLIB_HEADER}" NAME)

        if(IS_ABSOLUTE "${TAGLIB_HEADER}")
            set(TAGLIB_HEADER_PATH "${TAGLIB_HEADER}")
        else()
            set(TAGLIB_HEADER_PATH "${taglib_SOURCE_DIR}/taglib/${TAGLIB_HEADER}")
        endif()

        if(NOT EXISTS "${TAGLIB_HEADER_PATH}")
            set(TAGLIB_HEADER_PATH "${taglib_BINARY_DIR}/taglib/${TAGLIB_HEADER_NAME}")
        endif()

        if(NOT EXISTS "${TAGLIB_HEADER_PATH}")
            message(FATAL_ERROR "TagLib header not found: ${TAGLIB_HEADER}")
        endif()

        configure_file(
            "${TAGLIB_HEADER_PATH}"
            "${TAGLIB_ANDROID_INCLUDE_DIR}/taglib/${TAGLIB_HEADER_NAME}"
            COPYONLY
        )
    endforeach()
elseif(WIN32)
    find_package(TagLib REQUIRED)
    set(TAGLIB_LINK TagLib::TagLib)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(TAGLIB REQUIRED IMPORTED_TARGET taglib)
    set(TAGLIB_LINK PkgConfig::TAGLIB)
endif()

qt_standard_project_setup()

set(SOURCES
    src/main.cpp
    src/ThemeManager.cpp
    src/TrackModel.cpp
    src/PlaylistModel.cpp
    src/PlaylistFilterModel.cpp
    src/Library.cpp
    src/LibraryTrim.cpp
    src/LibraryPlayback.cpp
    src/LibraryFiles.cpp
    src/LibrarySort.cpp
    src/LibraryPlaylist.cpp
    src/DiscordRPC.cpp
    src/AudioVisualizer.cpp
    src/MusicSearchManager.cpp
)

if(UNIX AND NOT APPLE AND NOT ANDROID)
    list(APPEND SOURCES src/MprisController.cpp)
endif()

qt_add_executable(kute ${SOURCES})

if(ANDROID)
    add_android_openssl_libraries(kute)

    set_target_properties(kute PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/packaging/android"
        QT_ANDROID_APP_ICON "@drawable/kute"
    )
endif()

if(NOT DEFINED KUTE_VERSION_STRING)
    set(KUTE_VERSION_STRING "v9999")
endif()

target_compile_definitions(kute PRIVATE KUTE_VERSION_STRING="${KUTE_VERSION_STRING}")
message(STATUS "kute version string: ${KUTE_VERSION_STRING}")

qt_add_qml_module(kute
    URI Kute
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    NO_PLUGIN
    SOURCES
        src/SnowfallRenderer.h
        src/SnowfallRenderer.cpp
        src/StarfallRenderer.h
        src/StarfallRenderer.cpp
    QML_FILES
        qml/Main.qml
        qml/Icon.qml
        qml/NavBar.qml
        qml/InfoPanel.qml
        qml/PlayerBar.qml
        qml/Artists.qml
        qml/Albums.qml
        qml/Browse.qml
        qml/Discover.qml
        qml/TrimDialog.qml
        qml/SettingsView.qml
        qml/SearchView.qml
        qml/MetadataView.qml
        qml/LyricsView.qml
        qml/Sidebar.qml
        qml/ModalOverlay.qml
        qml/TrackList.qml
        qml/TrackItem.qml
        qml/SortMenu.qml
        qml/PlaylistPicker.qml
        qml/Playlists.qml
        qml/PlaylistList.qml
        qml/PlaylistDetail.qml
        qml/PlaylistItem.qml
        qml/PlaylistTrackItem.qml
        qml/FullscreenPlayer.qml
        qml/ChangelogView.qml
    RESOURCES
        resources/albedo-chibi.png
        resources/anko.png
        resources/agnes.png
        resources/shalltear.png
        resources/frieren.png
        resources/vivian.png
        resources/сhomusuke.png
        resources/femme.png
        resources/rize.png
)

qt_add_resources(kute "fonts"
    PREFIX "/fonts"
    BASE "resources/fonts"
    FILES
        resources/fonts/MaterialSymbolsRounded.ttf
)

target_include_directories(kute PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

if(ANDROID)
    target_include_directories(kute PRIVATE
        "${TAGLIB_ANDROID_INCLUDE_DIR}"
    )
endif()

target_link_libraries(kute PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Multimedia
    Qt6::Network
    ${TAGLIB_LINK}
)

if(UNIX AND NOT APPLE AND NOT ANDROID)
    target_link_libraries(kute PRIVATE Qt6::DBus)
endif()

if(WIN32)
    set_target_properties(kute PROPERTIES WIN32_EXECUTABLE TRUE)
    if(EXISTS "${CMAKE_SOURCE_DIR}/packaging/kute.rc")
        target_sources(kute PRIVATE "${CMAKE_SOURCE_DIR}/packaging/kute.rc")
    endif()
endif()

if(UNIX AND NOT APPLE AND NOT ANDROID)
    add_custom_command(TARGET kute POST_BUILD
        COMMAND ${CMAKE_STRIP} --strip-all $<TARGET_FILE:kute>
        COMMENT "Stripping kute")
endif()

if(UNIX AND NOT APPLE AND NOT ANDROID)
    include(GNUInstallDirs)
    install(TARGETS kute RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

    if(EXISTS "${CMAKE_SOURCE_DIR}/packaging/kute-qt.desktop")
        install(FILES "${CMAKE_SOURCE_DIR}/packaging/kute-qt.desktop"
                DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications)
    endif()

    if(EXISTS "${CMAKE_SOURCE_DIR}/packaging/kute.png")
        install(FILES "${CMAKE_SOURCE_DIR}/packaging/kute.png"
                DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/256x256/apps)
    endif()
endif()
