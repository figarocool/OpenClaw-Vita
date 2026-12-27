cmake_minimum_required(VERSION 3.2)

target_sources(openclaw
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/CaptionLetters.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Captions.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Language.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Captions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Language.cpp
)
