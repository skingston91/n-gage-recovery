# nglog.mdl: copy C:\Nokia\StarterMonLog.txt to the card and stop.
cmake_minimum_required(VERSION 3.19)
project(nglog CXX)

add_executable(nglog src/nglog.cpp)
ngage_gcc2_sources(src/nglog.cpp)
set_target_properties(nglog PROPERTIES SUFFIX ".mdl")
target_compile_definitions(nglog PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/nglog.exports" "CreateRecognizer__Fv\n")
target_link_options(nglog PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E5056"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/nglog.exports")
target_link_libraries(nglog PRIVATE apmime efsrv ws32 bitgdi fbscli gdi)
