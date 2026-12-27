cmake_minimum_required(VERSION 3.2)

target_sources(openclaw
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/IrcClient.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Race.h
    ${CMAKE_CURRENT_SOURCE_DIR}/IrcClient.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Race.cpp
)
