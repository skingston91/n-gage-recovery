# ngback.mdl: copy C: to E:\backup\C\ at boot. Read-only on C:.
# Resumes on the next boot if the phone powers off mid-copy.
cmake_minimum_required(VERSION 3.19)
project(ngback CXX)

add_executable(ngback src/ngback.cpp)
ngage_gcc2_sources(src/ngback.cpp)
set_target_properties(ngback PROPERTIES SUFFIX ".mdl")
target_compile_definitions(ngback PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ngback.exports" "CreateRecognizer__Fv\n")
target_link_options(ngback PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E5055"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/ngback.exports")
target_link_libraries(ngback PRIVATE apmime efsrv ws32 bitgdi fbscli gdi)
