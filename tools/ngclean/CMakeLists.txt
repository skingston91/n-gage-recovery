# ngclean.mdl: remove restored Java records and other files that crash Applications.
cmake_minimum_required(VERSION 3.19)
project(ngclean CXX)

add_executable(ngclean src/ngclean.cpp)
ngage_gcc2_sources(src/ngclean.cpp)
set_target_properties(ngclean PROPERTIES SUFFIX ".mdl")
target_compile_definitions(ngclean PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ngclean.exports" "CreateRecognizer__Fv\n")
target_link_options(ngclean PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E505A"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/ngclean.exports")
target_link_libraries(ngclean PRIVATE apmime efsrv ws32 bitgdi fbscli gdi)
