# ngrest.mdl: copy remaining C: user files to the card in small batches.
cmake_minimum_required(VERSION 3.19)
project(ngrest CXX)

add_executable(ngrest src/ngrest.cpp)
ngage_gcc2_sources(src/ngrest.cpp)
set_target_properties(ngrest PROPERTIES SUFFIX ".mdl")
target_compile_definitions(ngrest PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ngrest.exports" "CreateRecognizer__Fv\n")
target_link_options(ngrest PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E5058"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/ngrest.exports")
target_link_libraries(ngrest PRIVATE apmime efsrv ws32 bitgdi fbscli gdi)
