cmake_minimum_required(VERSION 3.2)

target_sources(openclaw
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/CheatCodes.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Console.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Credits.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Cutscene.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Dialogs.h
    ${CMAKE_CURRENT_SOURCE_DIR}/GameDialogs.h
    ${CMAKE_CURRENT_SOURCE_DIR}/GameHUD.h
    ${CMAKE_CURRENT_SOURCE_DIR}/HumanView.h
    ${CMAKE_CURRENT_SOURCE_DIR}/KeyBindings.h
    ${CMAKE_CURRENT_SOURCE_DIR}/MenuEffects.h
    ${CMAKE_CURRENT_SOURCE_DIR}/MovementController.h
    ${CMAKE_CURRENT_SOURCE_DIR}/RaceDialogs.h
    ${CMAKE_CURRENT_SOURCE_DIR}/RaceView.h
    ${CMAKE_CURRENT_SOURCE_DIR}/SystemFont.h
    ${CMAKE_CURRENT_SOURCE_DIR}/UserInterface.h
    ${CMAKE_CURRENT_SOURCE_DIR}/CheatCodes.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Console.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Credits.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Cutscene.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Dialogs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/GameDialogs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/GameHUD.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/HumanView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/KeyBindings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/MenuEffects.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/MovementController.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/RaceDialogs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/RaceView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UserInterface.cpp
)

add_subdirectory(ScoreScreen)
add_subdirectory(Touch)