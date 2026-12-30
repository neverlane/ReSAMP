# packs the game's .img archives into .img.zst, which the game reads in their place
find_package(Threads REQUIRED)
add_executable(imgzst imgzst.cpp rdo.cpp)
target_link_libraries(imgzst PRIVATE zstd Threads::Threads)
set_target_properties(imgzst PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
