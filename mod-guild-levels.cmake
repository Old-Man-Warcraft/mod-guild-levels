#
# Copy Lua extensions beside ALE when both modules are enabled.
#
if(MOD_ALE_FOUND)
  set(_GL_LUA_SRC "${CMAKE_SOURCE_DIR}/modules/mod-guild-levels/lua/extensions/guild_levels")
  if(EXISTS "${_GL_LUA_SRC}")
    if(WIN32)
      if(MSVC)
        set(_GL_MSVC_CFG "$(ConfigurationName)/")
      else()
        set(_GL_MSVC_CFG "")
      endif()
      add_custom_command(
        TARGET modules
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
                "${CMAKE_BINARY_DIR}/bin/${_GL_MSVC_CFG}lua_scripts/extensions/guild_levels"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${_GL_LUA_SRC}"
                "${CMAKE_BINARY_DIR}/bin/${_GL_MSVC_CFG}lua_scripts/extensions/guild_levels")
    else()
      add_custom_command(
        TARGET modules
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
                "${CMAKE_BINARY_DIR}/bin/lua_scripts/extensions/guild_levels"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${_GL_LUA_SRC}"
                "${CMAKE_BINARY_DIR}/bin/lua_scripts/extensions/guild_levels")
    endif()
    install(DIRECTORY "${_GL_LUA_SRC}/"
            DESTINATION "${CMAKE_INSTALL_PREFIX}/bin/lua_scripts/extensions/guild_levels")
  endif()
endif()
