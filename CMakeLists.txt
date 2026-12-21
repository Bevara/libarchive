cmake_minimum_required(VERSION 3.7)
project(Filters)

include(filters.cmake)

add_definitions(-fpic)

SET(LIBARCHIVE_SRC
        ${CMAKE_CURRENT_SOURCE_DIR}/dmx_comic.c
        ${CMAKE_CURRENT_SOURCE_DIR}/cb_archive.c
        ${CMAKE_CURRENT_SOURCE_DIR}/arc_stubs.c
)

# unarr reads RAR up to version 4, libarchive the rest; liblzma, zlib and
# bzip2 (the last two are emscripten's ports) are the compressions of 7z.
SET(LIBARCHIVE_LIBS
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libarchive.a
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libunarr.a
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/liblzma.a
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
        "-s USE_ZLIB=1 -s USE_BZIP2=1 -lz -lbz2"
        "1")
