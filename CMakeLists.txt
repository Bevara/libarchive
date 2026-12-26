cmake_minimum_required(VERSION 3.7)
project(Filters)

include(filters.cmake)

add_definitions(-fpic -fvisibility=hidden)

SET(LIBARCHIVE_SRC
        ${CMAKE_CURRENT_SOURCE_DIR}/dmx_comic.c
        ${CMAKE_CURRENT_SOURCE_DIR}/cb_archive.c
        ${CMAKE_CURRENT_SOURCE_DIR}/comic_page.c
        ${CMAKE_CURRENT_SOURCE_DIR}/arc_stubs.c
)

# unarr reads RAR up to version 4, libarchive RAR 5.
SET(LIBARCHIVE_LIBS
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libarchive.a
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libunarr.a
)

SET(LIBARCHIVE_INC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/include/libarchive
        ${CMAKE_CURRENT_SOURCE_DIR}/include/unarr
)

add_filter(libarchive
        "${LIBARCHIVE_SRC}"
        "${LIBARCHIVE_LIBS}"
        []
        ""
        "${LIBARCHIVE_INC}"
        ""
        "1")
