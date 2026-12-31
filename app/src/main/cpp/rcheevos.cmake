# The achievements of RetroAchievements: their own library, as it is (MIT, git submodule).
set(RCHEEVOS ${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/rcheevos)
file(GLOB RCHEEVOS_FILES ${RCHEEVOS}/src/rc_client.c ${RCHEEVOS}/src/rc_compat.c ${RCHEEVOS}/src/rc_util.c ${RCHEEVOS}/src/rc_version.c
  ${RCHEEVOS}/src/rapi/*.c ${RCHEEVOS}/src/rcheevos/*.c ${RCHEEVOS}/src/rhash/md5.c)
add_library(rcheevos STATIC ${RCHEEVOS_FILES})
target_include_directories(rcheevos PUBLIC ${RCHEEVOS}/include PRIVATE ${RCHEEVOS}/src)
target_compile_definitions(rcheevos PUBLIC RC_DISABLE_LUA)
target_compile_options(rcheevos PRIVATE -O2 -w -fvisibility=hidden)
