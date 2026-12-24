# ngput.mdl: copy recovered personal files and game saves back to C:.
cmake_minimum_required(VERSION 3.19)
project(ngput CXX)

add_executable(ngput src/ngput.cpp)
ngage_gcc2_sources(src/ngput.cpp)
set_target_properties(ngput PROPERTIES SUFFIX ".mdl")
target_compile_definitions(ngput PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ngput.exports" "CreateRecognizer__Fv\n")
target_link_options(ngput PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E5059"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/ngput.exports")
target_link_libraries(ngput PRIVATE apmime efsrv ws32 bitgdi fbscli gdi)
