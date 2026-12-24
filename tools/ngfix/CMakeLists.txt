# ngfix.mdl: delete two corrupt MIDP folders from C:. Does not format the drive.
cmake_minimum_required(VERSION 3.19)
project(ngfix CXX)

add_executable(ngfix src/ngfix.cpp)
ngage_gcc2_sources(src/ngfix.cpp)
set_target_properties(ngfix PROPERTIES SUFFIX ".mdl")
target_compile_definitions(ngfix PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ngfix.exports" "CreateRecognizer__Fv\n")
target_link_options(ngfix PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E5054"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/ngfix.exports")
target_link_libraries(ngfix PRIVATE apmime efsrv ws32 bitgdi fbscli gdi)
