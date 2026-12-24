# nglist.mdl: dump the phone's C: tree to the memory card at boot.
# Read-only on C:. Does not delete or format.
cmake_minimum_required(VERSION 3.19)
project(nglist CXX)

add_executable(nglist src/nglist.cpp)
ngage_gcc2_sources(src/nglist.cpp)
set_target_properties(nglist PROPERTIES SUFFIX ".mdl")
target_compile_definitions(nglist PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/nglist.exports" "CreateRecognizer__Fv\n")
target_link_options(nglist PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E5053"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/nglist.exports")
target_link_libraries(nglist PRIVATE apmime efsrv ws32 bitgdi fbscli gdi)
