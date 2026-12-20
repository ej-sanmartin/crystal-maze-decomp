# cmr_add_app(NAME <n> GEN_DIR <dir> [DLLS a.dll;b.dll] [LIBS recomp_d3d7;...]
#             [MAIN <file>] [SOURCES <files>...])
# One executable per lifted application: the lifter's function table is
# linked in (recomp_add_lifted), the guest image is read at run time. MAIN
# defaults to the generic host_main.cpp next to this file. Shared by
# experiments/recomp_host and experiments/native_app.
set(_CMR_APP_DIR "${CMAKE_CURRENT_LIST_DIR}")

function(cmr_add_app)
  cmake_parse_arguments(A "" "NAME;GEN_DIR;MAIN" "DLLS;LIBS;SOURCES" ${ARGN})
  if(NOT A_MAIN)
    set(A_MAIN "${_CMR_APP_DIR}/host_main.cpp")
  endif()
  recomp_add_lifted(${A_NAME}_lifted "${A_GEN_DIR}")
  add_executable(${A_NAME} "${A_MAIN}" ${A_SOURCES}
                 $<TARGET_OBJECTS:${A_NAME}_lifted>)
  target_link_libraries(${A_NAME} PRIVATE recomp_runtime ${A_LIBS})
  target_compile_features(${A_NAME} PRIVATE cxx_std_20)
  string(REPLACE ";" "," _dlls "${A_DLLS}")
  target_compile_definitions(${A_NAME} PRIVATE
    CMR_APP_ID="${A_NAME}" CMR_APP_DLLS="${_dlls}")
endfunction()
