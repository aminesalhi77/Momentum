    # CMakeLists.txt — Momentum (Qt 6 Widgets, C++17 + C99)
    cmake_minimum_required(VERSION 3.21)

    project(Momentum VERSION 1.0.0 LANGUAGES C CXX
            DESCRIPTION "Ranked desktop fitness tracker")
            # Qt6 shared libs export protected symbols (qt_resourceFeatureZstd); all our static
# libs are linked into an executable against them, so build them as PIC.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_C_STANDARD 99)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTORCC ON)
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTOUIC_SEARCH_PATHS ${CMAKE_CURRENT_SOURCE_DIR}/src/ui)

    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
    endif()

    option(MOMENTUM_BUILD_TESTS "Build Qt Test unit tests" ON)
    option(MOMENTUM_BUILD_TOOLS "Build the asset gallery tool" ON)
    # Play needs a higher versionCode for every upload; CI passes its run number.
    set(MOMENTUM_VERSION_CODE 1 CACHE STRING "Android versionCode")
    option(MOMENTUM_USE_SODIUM  "Hash passwords with libsodium Argon2id (falls back to PBKDF2)" ON)

    # Qt 6.4 is the floor (Ubuntu 24.04 ships 6.4.2); 6.6+ recommended.
    find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Sql Svg Network Concurrent LinguistTools)
    find_package(Qt6 6.4 OPTIONAL_COMPONENTS Charts Multimedia Test TextToSpeech)

    # ---------------------------------------------------------------- libsodium (pinned >= 1.0.18)
    set(MOMENTUM_HAVE_SODIUM OFF)
    if(MOMENTUM_USE_SODIUM)
        find_package(unofficial-sodium CONFIG QUIET)            # vcpkg (Windows)
        if(unofficial-sodium_FOUND)
            set(SODIUM_TARGET unofficial-sodium::sodium)
            set(MOMENTUM_HAVE_SODIUM ON)
        else()
            find_package(PkgConfig QUIET)
            if(PkgConfig_FOUND)
                pkg_check_modules(SODIUM IMPORTED_TARGET libsodium>=1.0.18)
                if(SODIUM_FOUND)
                    set(SODIUM_TARGET PkgConfig::SODIUM)
                    set(MOMENTUM_HAVE_SODIUM ON)
                endif()
            endif()
        endif()
        if(NOT MOMENTUM_HAVE_SODIUM)
            message(WARNING "libsodium >= 1.0.18 not found: passwords use PBKDF2-SHA256 (600k rounds)")
        endif()
    endif()

    if(MSVC)
        # M_PI & friends in <cmath>/<math.h>; keep windows.h from defining min/max macros
        add_compile_definitions(_USE_MATH_DEFINES NOMINMAX)
        add_compile_options(/utf-8)          # sources contain UTF-8 literals (—, ×, ·)
        set(MOMENTUM_WARNINGS /W4 /permissive-)
    else()
        set(MOMENTUM_WARNINGS -Wall -Wextra)
    endif()

    # ---------------------------------------------------------------- C module (pose maths)
    add_library(momentum_cmath STATIC
        src/c_math/rig_interp.c
        src/c_math/rig_interp.h)
    target_include_directories(momentum_cmath PUBLIC src/c_math)
    if(NOT MSVC)
        target_link_libraries(momentum_cmath PUBLIC m)
        target_compile_options(momentum_cmath PRIVATE -Wall -Wextra -pedantic)
    endif()

    # ---------------------------------------------------------------- core: models, ranking, catalog, poses, DB
    add_library(momentum_core STATIC
        src/core/leagues.h            src/core/leagues.cpp
        src/core/models.h             src/core/models.cpp
        src/core/ranking.h            src/core/ranking.cpp
        src/core/exercisecatalog.h    src/core/exercisecatalog.cpp
        src/core/achievements.h       src/core/achievements.cpp
        src/core/quests.h             src/core/quests.cpp
        src/core/progression.h        src/core/progression.cpp
        src/core/poselibrary.h        src/core/poselibrary.cpp
        src/core/training.h           src/core/training.cpp
        src/core/seasons.h            src/core/seasons.cpp
        src/db/database.h             src/db/database.cpp
        src/db/schema.sql)
    target_include_directories(momentum_core PUBLIC src src/core src/db)
    target_link_libraries(momentum_core PUBLIC Qt6::Core Qt6::Gui Qt6::Sql momentum_cmath)
    target_compile_options(momentum_core PRIVATE ${MOMENTUM_WARNINGS})
    qt_add_resources(momentum_core "schema" PREFIX "/db" BASE src/db FILES src/db/schema.sql)

    # ---------------------------------------------------------------- art: rendered assets + QPainter effects
    add_library(momentum_art STATIC
        src/assets_proc/artutil.h
        src/assets_proc/logo.h         src/assets_proc/logo.cpp
        src/assets_proc/emblem.h       src/assets_proc/emblem.cpp
        src/assets_proc/trophy.h       src/assets_proc/trophy.cpp
        src/assets_proc/figure.h       src/assets_proc/figure.cpp
        src/assets_proc/avatar.h       src/assets_proc/avatar.cpp
        src/assets_proc/rigrenderer.h  src/assets_proc/rigrenderer.cpp
        src/assets_proc/rigclips.h     src/assets_proc/rigclips.cpp
        src/assets_proc/rendered.h     src/assets_proc/rendered.cpp
        src/assets_proc/coach2d.h      src/assets_proc/coach2d.cpp
        src/assets_proc/trophyfx.h     src/assets_proc/trophyfx.cpp
        src/assets_proc/portrait.h     src/assets_proc/portrait.cpp
        src/assets_proc/resources.cpp)
    target_include_directories(momentum_art PUBLIC src/assets_proc)
    target_link_libraries(momentum_art PUBLIC momentum_core Qt6::Gui)

    # Rendered assets (tools/render, Blender): exercise clips and the badge / trophy / avatar art (~65 MB).
    # qt_add_big_resources makes rcc patch the data straight into an object file, so no giant generated
    # C++ array has to be compiled (that needs several GB of RAM). The .qrc lists are generated here.
    file(GLOB_RECURSE MOMENTUM_RIG_ASSETS CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
        assets/rigs/*.jpg assets/rigs/*.png assets/rigs/*.json)
    file(GLOB_RECURSE MOMENTUM_ART_ASSETS CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
        assets/art/*.png assets/art/*.json)
    function(momentum_write_qrc qrc prefix base)
        set(body "<!DOCTYPE RCC><RCC version=\"1.0\"><qresource prefix=\"${prefix}\">\n")
        foreach(f IN LISTS ARGN)
            file(RELATIVE_PATH rel ${CMAKE_CURRENT_SOURCE_DIR}/${base} ${CMAKE_CURRENT_SOURCE_DIR}/${f})
            string(APPEND body "  <file alias=\"${rel}\">${CMAKE_CURRENT_SOURCE_DIR}/${f}</file>\n")
        endforeach()
        string(APPEND body "</qresource></RCC>\n")
        file(WRITE ${qrc}.in "${body}")
        configure_file(${qrc}.in ${qrc} COPYONLY)     # only touches the .qrc when the list changed
    endfunction()
    set(MOMENTUM_BIG_QRC "")
    # The exercise previews are now the live-drawn 2D coach (src/assets_proc/coach2d.cpp). The old
    # Blender clips (assets/rigs, ~55 MB) are no longer packaged unless explicitly asked for.
    option(MOMENTUM_BUNDLE_3D_CLIPS "Package the legacy pre-rendered 3D exercise clips" OFF)
    if(MOMENTUM_RIG_ASSETS AND MOMENTUM_BUNDLE_3D_CLIPS)
        momentum_write_qrc(${CMAKE_CURRENT_BINARY_DIR}/rigclips.qrc "/rigs" assets/rigs ${MOMENTUM_RIG_ASSETS})
        list(APPEND MOMENTUM_BIG_QRC ${CMAKE_CURRENT_BINARY_DIR}/rigclips.qrc)
        target_compile_definitions(momentum_art PRIVATE MOMENTUM_HAS_RIGCLIPS)
    endif()
    if(MOMENTUM_ART_ASSETS)
        momentum_write_qrc(${CMAKE_CURRENT_BINARY_DIR}/renderedart.qrc "/art" assets/art ${MOMENTUM_ART_ASSETS})
        list(APPEND MOMENTUM_BIG_QRC ${CMAKE_CURRENT_BINARY_DIR}/renderedart.qrc)
        target_compile_definitions(momentum_art PRIVATE MOMENTUM_HAS_RENDEREDART)
    endif()
    if(MOMENTUM_BIG_QRC)
        qt_add_big_resources(MOMENTUM_BIG_RCC ${MOMENTUM_BIG_QRC})
        target_sources(momentum_art PRIVATE ${MOMENTUM_BIG_RCC})
    endif()

    # ---------------------------------------------------------------- services (DB worker, accounts, ranking, sync)
    add_library(momentum_services STATIC
        src/services/platform.h        src/services/platform.cpp
        src/services/crashguard.h      src/services/crashguard.cpp
        src/services/cloudservice.h    src/services/cloudservice.cpp
        src/services/snapshot.h
        src/services/dbexecutor.h       src/services/dbexecutor.cpp
        src/services/passwordhasher.h   src/services/passwordhasher.cpp
        src/services/rankingservice.h   src/services/rankingservice.cpp
        src/services/appcontext.h       src/services/appcontext.cpp
        src/services/appsettings.h      src/services/appsettings.cpp
        src/services/syncservice.h      src/services/syncservice.cpp
        src/services/soundservice.h     src/services/soundservice.cpp
        src/services/exporter.h         src/services/exporter.cpp)
    target_include_directories(momentum_services PUBLIC src/services)
    target_link_libraries(momentum_services PUBLIC momentum_art Qt6::Concurrent Qt6::Network)
    # Cloud accounts (Supabase): the project URL and public anon key come from the build (CI secrets)
    set(MOMENTUM_SUPABASE_URL "" CACHE STRING "Supabase project URL, e.g. https://xyz.supabase.co")
    set(MOMENTUM_SUPABASE_ANON_KEY "" CACHE STRING "Supabase anon (public) key")
    target_compile_definitions(momentum_services PRIVATE MOMENTUM_SUPABASE_URL="${MOMENTUM_SUPABASE_URL}"
                                                         MOMENTUM_SUPABASE_ANON_KEY="${MOMENTUM_SUPABASE_ANON_KEY}")
    if(MOMENTUM_HAVE_SODIUM)
        target_link_libraries(momentum_services PRIVATE ${SODIUM_TARGET})
        target_compile_definitions(momentum_services PRIVATE MOMENTUM_HAVE_SODIUM)
    endif()
    if(TARGET Qt6::TextToSpeech)
        target_link_libraries(momentum_services PRIVATE Qt6::TextToSpeech)
        target_compile_definitions(momentum_services PRIVATE MOMENTUM_HAVE_SPEECH)
    endif()
    if(TARGET Qt6::Multimedia)
        target_link_libraries(momentum_services PRIVATE Qt6::Multimedia)
        target_compile_definitions(momentum_services PRIVATE MOMENTUM_HAVE_MULTIMEDIA)
    endif()

    # ---------------------------------------------------------------- widgets (animated UI kit) + theme
    add_library(momentum_widgets STATIC
        src/theme/theme.h               src/theme/theme.cpp
        src/widgets/fx.h                src/widgets/fx.cpp
        src/widgets/artwidgets.h        src/widgets/artwidgets.cpp
        src/widgets/gauges.h            src/widgets/gauges.cpp
        src/widgets/rigplayer.h         src/widgets/rigplayer.cpp
        src/widgets/overlays.h          src/widgets/overlays.cpp)
    target_include_directories(momentum_widgets PUBLIC src/theme src/widgets)
    target_link_libraries(momentum_widgets PUBLIC momentum_art Qt6::Widgets)
    qt_add_resources(momentum_widgets "fonts" PREFIX "/fonts" BASE assets/fonts FILES
        assets/fonts/Inter-Regular.otf assets/fonts/Inter-Medium.otf assets/fonts/Inter-SemiBold.otf
        assets/fonts/Inter-Bold.otf assets/fonts/InterDisplay-Bold.otf assets/fonts/InterDisplay-ExtraBold.otf)

    # ---------------------------------------------------------------- the application
    set(MOMENTUM_UI
        src/ui/login.ui
        src/ui/dashboard.ui
        src/ui/trophyroom.ui
        src/ui/leaderboard.ui
        src/ui/settings.ui)

    # Pages + main window live in a static library so the UI smoke test can drive the real window.
    add_library(momentum_app STATIC
        src/pages/trainingwidgets.h    src/pages/trainingwidgets.cpp
        src/app/mainwindow.h            src/app/mainwindow.cpp
        src/app/demo.h                  src/app/demo.cpp
        src/pages/avatareditor.h        src/pages/avatareditor.cpp
        src/pages/loginpage.h           src/pages/loginpage.cpp
        src/pages/dashboardpage.h       src/pages/dashboardpage.cpp
        src/pages/workoutpages.h        src/pages/workoutpages.cpp
        src/pages/rankpages.h           src/pages/rankpages.cpp
        src/pages/profilepage.h         src/pages/profilepage.cpp
        src/pages/onboarding.h          src/pages/onboarding.cpp
        src/pages/progressphotos.h      src/pages/progressphotos.cpp
        src/services/filebridge.h       src/services/filebridge.cpp
        ${MOMENTUM_UI})
    target_include_directories(momentum_app PUBLIC src/app src/pages)
    target_link_libraries(momentum_app PUBLIC momentum_services momentum_widgets Qt6::Widgets Qt6::Svg)
    target_compile_definitions(momentum_app PUBLIC MOMENTUM_VERSION="${PROJECT_VERSION}")
    target_compile_options(momentum_app PRIVATE ${MOMENTUM_WARNINGS})
    if(TARGET Qt6::Charts)
        target_link_libraries(momentum_app PUBLIC Qt6::Charts)
        target_compile_definitions(momentum_app PRIVATE MOMENTUM_HAVE_CHARTS)
    endif()

    if(WIN32)
        set(MOMENTUM_WIN_RC src/app/momentum.rc)      # exe icon in Explorer / taskbar
    endif()
    qt_add_executable(momentum WIN32 MACOSX_BUNDLE src/main.cpp ${MOMENTUM_WIN_RC})
    target_link_libraries(momentum PRIVATE momentum_app)
    if(ANDROID)
        # Android package: manifest, launcher icons (assets/brand → android/res) and versioning.
        set_target_properties(momentum PROPERTIES
            QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
            QT_ANDROID_PACKAGE_NAME "app.momentum.fitness"
            QT_ANDROID_APP_NAME "Momentum"
            QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
            QT_ANDROID_VERSION_CODE ${MOMENTUM_VERSION_CODE}
            QT_ANDROID_MIN_SDK_VERSION 28
            # Google Play: new apps and updates must target Android 16 (API 36) from 31 Aug 2026
            QT_ANDROID_TARGET_SDK_VERSION 36
            QT_ANDROID_COMPILE_SDK_VERSION 36)
    endif()
    target_compile_options(momentum PRIVATE ${MOMENTUM_WARNINGS})
    set_target_properties(momentum PROPERTIES OUTPUT_NAME Momentum)

    # English is the source language; Romanian ships compiled into the binary as :/i18n/momentum_ro.qm
    qt_add_translations(momentum TS_FILES translations/momentum_ro.ts RESOURCE_PREFIX "/i18n")

    install(TARGETS momentum RUNTIME DESTINATION bin BUNDLE DESTINATION .)

    # ---------------------------------------------------------------- tools
    if(MOMENTUM_BUILD_TOOLS)
        # Renders every emblem, trophy, avatar stage and exercise rig to PNG sheets for review.
        add_executable(momentum_gallery tools/gallery.cpp)
        target_link_libraries(momentum_gallery PRIVATE momentum_art)
        # Exports solved exercise rigs as JSON for the Blender render pipeline (tools/render).
        add_executable(momentum_rigexport tools/rigexport.cpp)
        target_link_libraries(momentum_rigexport PRIVATE momentum_core)
        # Contact sheet of the 2D coach across every exercise (review tool).
        add_executable(momentum_coachsheet tools/coachsheet.cpp)
        target_link_libraries(momentum_coachsheet PRIVATE momentum_art)
        add_executable(momentum_portraitsheet tools/portraitsheet.cpp)
        target_link_libraries(momentum_portraitsheet PRIVATE momentum_art)
        add_executable(momentum_fxsheet tools/fxsheet.cpp)
        target_link_libraries(momentum_fxsheet PRIVATE momentum_art)
    endif()

    # ---------------------------------------------------------------- tests
    if(MOMENTUM_BUILD_TESTS AND TARGET Qt6::Test)
        enable_testing()
        foreach(t ranking database rig)
            add_executable(tst_${t} tests/tst_${t}.cpp)
            target_link_libraries(tst_${t} PRIVATE momentum_core Qt6::Test)
            add_test(NAME ${t} COMMAND tst_${t})
            set_tests_properties(${t} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
        endforeach()
        # UI smoke test: real MainWindow, real mouse events routed through the window (hit-testing included)
        add_executable(tst_ui tests/tst_ui.cpp)
        target_link_libraries(tst_ui PRIVATE momentum_app Qt6::Test)
        add_test(NAME ui COMMAND tst_ui)
        set_tests_properties(ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
        # cloud client against an in-process fake Supabase (no network needed)
        add_executable(tst_cloud tests/tst_cloud.cpp)
        target_link_libraries(tst_cloud PRIVATE momentum_services Qt6::Test)
        add_test(NAME cloud COMMAND tst_cloud)
        set_tests_properties(cloud PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    endif()
