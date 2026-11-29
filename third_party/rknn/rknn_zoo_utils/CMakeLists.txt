add_library(fileutils STATIC file_utils.c)
target_include_directories(fileutils PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_library(imageutils STATIC image_utils.c)
target_include_directories(imageutils PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})