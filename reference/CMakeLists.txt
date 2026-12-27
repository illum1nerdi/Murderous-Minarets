cmake_minimum_required(VERSION 3.20)
project(DeadlyTowersReference C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(NESRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/nesrecomp" CACHE PATH "NESRecomp engine checkout")
set(NESRECOMP_ROM "" CACHE FILEPATH "Deadly Towers (USA) ROM image (not distributed)")

include("${NESRECOMP_ROOT}/runner/cyc/project.cmake")

# recomp-ui/ beside this file supplies the launcher and controller binding page.
nesrecomp_add_cycle_game(DeadlyTowersReference
    ROM "${NESRECOMP_ROM}"
    GAME_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/game.toml"
    PLAYERS 1)
