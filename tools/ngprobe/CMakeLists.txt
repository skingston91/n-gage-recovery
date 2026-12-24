# ngprobe.mdl: boot diagnostic for a white-screen N-Gage.
# Loads from E:\system\recogs\, writes E:\probe\probe.txt, and paints status
# on the LCD. It does not delete or format anything.
cmake_minimum_required(VERSION 3.19)
project(ngprobe CXX)

add_executable(ngprobe src/ngprobe.cpp)
ngage_gcc2_sources(src/ngprobe.cpp)
set_target_properties(ngprobe PROPERTIES SUFFIX ".mdl")
target_compile_definitions(ngprobe PRIVATE __DLL__)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ngprobe.exports" "CreateRecognizer__Fv\n")
target_link_options(ngprobe PRIVATE --dll "--uid2=0x10003A19" "--uid3=0x0E4E5052"
                    "--exports=${CMAKE_CURRENT_BINARY_DIR}/ngprobe.exports")
target_link_libraries(ngprobe PRIVATE apmime efsrv ws32 bitgdi fbscli gdi aknnotify avkon)
