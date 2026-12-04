set(VERSION_MAJOR "${${PROJECT_NAME}_VERSION_MAJOR}")
set(VERSION_MINOR "${${PROJECT_NAME}_VERSION_MINOR}")
set(VERSION_PATCH "${${PROJECT_NAME}_VERSION_PATCH}")

message(STATUS "${PROJECT_VERSION}: ${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_PATCH}")

if ( IS_DIRECTORY ${PROJECT_NAME} )
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/config/version.hpp.in"
                "${CMAKE_CURRENT_SOURCE_DIR}/${PROJECT_NAME}/version.hpp" )
endif()

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/config/version.yml.in"
               "${CMAKE_CURRENT_SOURCE_DIR}/version.yml" )
