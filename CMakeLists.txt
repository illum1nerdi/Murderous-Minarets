cmake_minimum_required(VERSION 3.20)
include(cmake/version.cmake)
project(MurderousMinarets LANGUAGES C)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Use an installed SDL3 when there is one, else build it from source.
find_package(SDL3 3.4 CONFIG QUIET)
if(NOT SDL3_FOUND)
    include(FetchContent)
    FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.4.22 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(SDL3)
endif()

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# The game rules: plain C with no platform code.
add_library(game STATIC src/game/changes.c src/game/rom.c src/game/room.c src/game/links.c src/game/game.c src/game/camera.c src/game/enemies.c src/game/depth.c src/game/bosses.c src/game/bells.c src/game/coins.c src/game/chests.c src/game/ending.c src/game/ending_art.c src/game/render.c)
target_include_directories(game PUBLIC src)
target_sources(game PRIVATE src/game/map.c src/game/minimap.c src/game/world.c src/game/ways.c src/game/names.c src/game/buttons.c src/game/maze.c src/game/shopdoors.c src/game/items.c src/game/item_art.c src/game/inventory.c src/game/shield.c src/game/treasures.c src/game/menu.c src/game/menu_ledger.c src/game/menu_art.c src/game/merchant.c src/game/merchant_art.c src/game/menu_draw.c src/game/options.c src/game/controls.c src/game/bindmenu.c src/game/pause.c)
target_sources(game PRIVATE src/game/worldmap.c src/game/areamap.c src/game/worldmap_art.c)
target_sources(game PRIVATE src/game/status.c src/game/status_art.c)
target_sources(game PRIVATE src/game/art.c src/game/enemy_art.c src/game/enemy_paint.c src/game/enemy_swap.c src/game/sprite_art.c src/game/pedestal_art.c src/game/scenery.c src/game/scenery_art.c src/game/colors.c src/game/rich_art.c src/game/rich_room.c src/game/rich_page.c src/game/rich_scene.c)
if(UNIX)
    target_link_libraries(game PUBLIC m)
endif()
target_sources(game PRIVATE src/game/finds.c src/game/secondmap.c src/game/dungeonmap.c)
target_sources(game PRIVATE src/game/sound.c src/game/arrange.c src/game/arrangements.c src/game/samples.c)
target_sources(game PRIVATE src/game/save.c src/game/savemenu.c)
target_sources(game PRIVATE src/game/title.c src/game/title_art.c src/game/updatebox.c)

# The debug console, but for its window: also plain C.
add_library(console STATIC src/debug/console.c src/debug/commands.c)
target_link_libraries(console PUBLIC game)

set(PROGRAM_SOURCES src/main.c src/platform/overlay.c src/platform/input.c src/platform/bindings.c src/platform/screen.c src/platform/second.c src/platform/signal.c src/platform/audio.c src/platform/apu.c src/platform/savefile.c src/platform/folder.c src/platform/settings.c src/platform/romfile.c src/platform/zip.c src/platform/askrom.c src/platform/suspend.c src/platform/touch.c src/platform/icon.c src/platform/icon_art.c)
list(APPEND PROGRAM_SOURCES src/platform/update.c src/platform/release.c src/platform/sha256.c src/platform/fetch.c)
set_source_files_properties(src/main.c src/platform/update.c PROPERTIES COMPILE_DEFINITIONS "GAME_VERSION=\"${VERSION}\"")
if(UPDATE_SOURCE)
    add_compile_definitions(UPDATE_SOURCE="${UPDATE_SOURCE}")
endif()
if(ANDROID)
    add_library(main SHARED ${PROGRAM_SOURCES}) # the name SDL's activity loads
    target_link_libraries(main PRIVATE console game SDL3::SDL3)
    return() # android/ does the rest; the checks run on a PC
endif()
add_executable(MurderousMinarets WIN32 ${PROGRAM_SOURCES})
target_link_libraries(MurderousMinarets PRIVATE console game SDL3::SDL3)
if(WIN32)
    target_link_libraries(MurderousMinarets PRIVATE winhttp)
    enable_language(RC)
    target_sources(MurderousMinarets PRIVATE src/platform/icon.rc)
    set_source_files_properties(src/platform/icon.rc PROPERTIES INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR} OBJECT_DEPENDS ${CMAKE_SOURCE_DIR}/assets/icon/MurderousMinarets.ico)
    add_custom_command(TARGET MurderousMinarets POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:MurderousMinarets>)
    if(MINGW)
        target_link_options(MurderousMinarets PRIVATE -static-libgcc)
        # MSYS2's SDL3.dll needs this one as well.
        get_filename_component(_mingw_bin "${CMAKE_C_COMPILER}" DIRECTORY)
        if(EXISTS "${_mingw_bin}/libiconv-2.dll")
            add_custom_command(TARGET MurderousMinarets POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_mingw_bin}/libiconv-2.dll" $<TARGET_FILE_DIR:MurderousMinarets>)
        endif()
    endif()
endif()

# Steps the rules without a window; tests/compare_reference.py drives it.
add_executable(sim tests/sim.c)
target_link_libraries(sim PRIVATE game)

# Plays pieces without a sound card; tests/compare_sound.py drives it.
add_executable(tune tests/tune.c src/platform/apu.c)
target_link_libraries(tune PRIVATE game)
add_executable(sound_check tests/sound_check.c src/platform/apu.c)
target_link_libraries(sound_check PRIVATE game)

add_executable(map_check tests/map_check.c)
target_link_libraries(map_check PRIVATE game)

# Every enemy on every floor it can be on: which blend in, and what they wear instead.
add_executable(swap_check tests/swap_check.c)
target_link_libraries(swap_check PRIVATE game)

# The map against everywhere the prince can walk.
add_executable(reach tests/reach.c)
target_link_libraries(reach PRIVATE game)

# The map of the world against the ROM; tests/compare_mazes.py uses it too.
add_executable(world tests/world.c)
target_link_libraries(world PRIVATE game)

# Puts the marker everywhere the prince can be; with a file name, saves the picture.
add_executable(worldmap_check tests/worldmap_check.c)
target_link_libraries(worldmap_check PRIVATE game)

# The dungeons' Maps and Compasses: how often enemies drop them, taking them, and what they show.
add_executable(finds_check tests/finds_check.c)
target_link_libraries(finds_check PRIVATE game)

# The rooms with the status bar in the way against the original's rules.
add_executable(status_check tests/status_check.c)
target_link_libraries(status_check PRIVATE game)

# The status screen and the merchants' screen, played with buttons.
add_executable(menu_check tests/menu_check.c)
target_link_libraries(menu_check PRIVATE game)

# The pause screen: its row of buttons, the options and what is remembered of them.
add_executable(pause_check tests/pause_check.c src/platform/settings.c src/platform/bindings.c src/platform/folder.c src/platform/signal.c)
target_link_libraries(pause_check PRIVATE game SDL3::SDL3)

# Buying, carrying and wearing; tests/compare_items.py checks what each item does.
add_executable(items_check tests/items_check.c)
target_link_libraries(items_check PRIVATE game)

# Holding up the shield: his pace, shots, and what a hit from each side costs.
add_executable(shield_check tests/shield_check.c)
target_link_libraries(shield_check PRIVATE game)

# How far a hit throws him, and how long he is safe after it.
add_executable(hit_check tests/hit_check.c)
target_link_libraries(hit_check PRIVATE game)

# Where enemies stand on the floor: who hits whom, and who is drawn in front.
add_executable(depth_check tests/depth_check.c)
target_link_libraries(depth_check PRIVATE game)

# Coming into a dungeon room: no monster may hit him at once.
add_executable(arrival_check tests/arrival_check.c)
target_link_libraries(arrival_check PRIVATE game)

# Falls off the deadly edges.
add_executable(fall_check tests/fall_check.c)
target_link_libraries(fall_check PRIVATE game)

# Saving and loading in every room, and what a damaged save does.
add_executable(save_check tests/save_check.c)
target_link_libraries(save_check PRIVATE game)

# Finding, refusing and remembering the ROM file.
add_executable(romfile_check tests/romfile_check.c src/platform/romfile.c src/platform/zip.c src/platform/folder.c)
target_link_libraries(romfile_check PRIVATE game SDL3::SDL3)

# Unpacks zip files; tests/compare_zip.py packs and damages them.
add_executable(zip_check tests/zip_check.c src/platform/zip.c)
target_include_directories(zip_check PRIVATE src)

# Checks what coins enemies and bosses leave.
add_executable(coins_check tests/coins_check.c)
target_link_libraries(coins_check PRIVATE game)

# The new graphics must not change the rules, nor reach outside the original's pictures.
add_executable(art_check tests/art_check.c)
target_link_libraries(art_check PRIVATE game)

# The bells, the gate and the ending, from start to finish.
add_executable(play_check tests/play_check.c)
target_link_libraries(play_check PRIVATE game)

# The title screen: its scenes and choices, and what it looks like.
add_executable(title_check tests/title_check.c)
target_link_libraries(title_check PRIVATE game)

# What GitHub says about a release, checksums, and the box that asks; tests/compare_update.py
# updates whole packages from a stand-in for GitHub.
add_executable(update_check tests/update_check.c src/platform/release.c src/platform/sha256.c)
target_link_libraries(update_check PRIVATE game SDL3::SDL3)

# The debug console: every switch flipped, every command, played with buttons and keys.
add_executable(console_check tests/console_check.c)
target_link_libraries(console_check PRIVATE console)

# The repainted rooms must stay within the NES's colors.
add_executable(scenery_check tests/scenery_check.c)
target_link_libraries(scenery_check PRIVATE game)

# The holes at the dungeon entrances, and that nobody has to fall into one.
add_executable(hole_check tests/hole_check.c)
target_link_libraries(hole_check PRIVATE game)

# The hearts that raise his most health: where they are, and that he can get to them.
add_executable(hearts_check tests/hearts_check.c)
target_link_libraries(hearts_check PRIVATE game)

# The health of the enemies in each dungeon.
add_executable(shopdoor_check tests/shopdoor_check.c)
target_link_libraries(shopdoor_check PRIVATE game)
# What the enemies of the last dungeons cost him, by his armor.
add_executable(dungeonharm_check tests/dungeonharm_check.c)
target_link_libraries(dungeonharm_check PRIVATE game)
# What the enemies of the towers cost him, by his armor.
add_executable(towerharm_check tests/towerharm_check.c)
target_link_libraries(towerharm_check PRIVATE game)
# How many blows the enemies of the towers take from each sword.
add_executable(towers_check tests/towers_check.c)
target_link_libraries(towers_check PRIVATE game)
add_executable(weaker_check tests/weaker_check.c)
target_link_libraries(weaker_check PRIVATE game)

# The ball chain of the dungeons must not throw the prince back out of the door.
add_executable(chain_check tests/chain_check.c)
target_link_libraries(chain_check PRIVATE game)

# The camera that looks ahead: turning, taps, hits, and the edges of every room.
add_executable(camera_check tests/camera_check.c)
target_link_libraries(camera_check PRIVATE game)

# The wide picture: its edges, what is in it, and how much harder it makes things.
add_executable(wide_check tests/wide_check.c)
target_link_libraries(wide_check PRIVATE game)

# Which controller he plays with, and what its buttons do, on virtual ones of each kind.
add_executable(pad_check tests/pad_check.c src/platform/input.c src/platform/bindings.c src/platform/settings.c src/platform/folder.c)
target_link_libraries(pad_check PRIVATE game SDL3::SDL3)

# Fingers on a phone's touch controls.
add_executable(touch_check tests/touch_check.c src/platform/touch.c)
target_link_libraries(touch_check PRIVATE game SDL3::SDL3)

# What a release holds: `cmake --build build --target package` packs it, for players and for
# RecompLauncher, which reads recomplauncher.json from the top of the zip. Never a ROM.
# Configure a release with -DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON, so that SDL3 needs no other library.
if(WIN32)
    install(TARGETS MurderousMinarets RUNTIME DESTINATION .)
    install(FILES $<TARGET_FILE:SDL3::SDL3> DESTINATION .)
    if(SDL3_FOUND AND EXISTS "${_mingw_bin}/libiconv-2.dll")
        install(FILES "${_mingw_bin}/libiconv-2.dll" DESTINATION .)
    endif()
    install(FILES recomplauncher.json README.md DESTINATION .)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
    set(CPACK_PACKAGE_FILE_NAME "MurderousMinarets-v${VERSION}-Windows-x64")
    if(VERSION) # else there is nothing to call it
        include(CPack)
    endif()
endif()

# On Linux packaging/linux/appimage.sh packs what these install.
if(UNIX AND NOT APPLE AND NOT ANDROID)
    include(GNUInstallDirs)
    set_target_properties(MurderousMinarets PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
    install(TARGETS MurderousMinarets RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT game)
    install(FILES packaging/linux/MurderousMinarets.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT game)
    install(FILES assets/icon/256.png RENAME MurderousMinarets.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps COMPONENT game)
    if(NOT SDL3_FOUND AND TARGET SDL3-shared)
        install(TARGETS SDL3-shared LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT game NAMELINK_SKIP)
        install(FILES ${sdl3_SOURCE_DIR}/LICENSE.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/SDL3 COMPONENT game)
    endif()
endif()
