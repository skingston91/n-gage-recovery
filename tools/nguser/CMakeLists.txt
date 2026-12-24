# nguser.mdl: copy personal C: files to the card in small batches.
cmake_minimum_required(VERSION 3.19)
project(nguser CXX)

add_executable(nguser src/nguser.cpp)
ngage_gcc2_sources(src/nguser.cpp)
set_target_properties(nguser PROPERTIES SUFFIX ".mdl")
target_compile_definitions(nguser PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/nguser.exports" "CreateRecognizer__Fv\n")
target_link_options(nguser PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E5057"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/nguser.exports")
target_link_libraries(nguser PRIVATE apmime efsrv ws32 bitgdi fbscli gdi)
