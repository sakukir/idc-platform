add_library(project_tools_common STATIC _tools.cpp)

target_include_directories(project_tools_common
    PUBLIC
        ${PROJECT_SOURCE_DIR}/public
        ${PROJECT_SOURCE_DIR}/tools/cpp
)

target_link_libraries(project_tools_common
    PUBLIC
        project_public
        project_oracle
)

set_target_properties(project_tools_common PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tools
)

function(add_project_tool target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/public ${PROJECT_SOURCE_DIR}/tools/cpp)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tools)
endfunction()

add_project_tool(procctl procctl.cpp)
add_project_tool(checkproc checkproc.cpp)
target_link_libraries(checkproc PRIVATE project_public)

add_project_tool(deletefiles deletefiles.cpp)
target_link_libraries(deletefiles PRIVATE project_public)

add_project_tool(gzipfiles gzipfiles.cpp)
target_link_libraries(gzipfiles PRIVATE project_public)

add_project_tool(ftpgetfiles ftpgetfiles.cpp)
target_link_libraries(ftpgetfiles PRIVATE project_public project_ftp)

add_project_tool(ftpputfiles ftpputfiles.cpp)
target_link_libraries(ftpputfiles PRIVATE project_public project_ftp)

add_project_tool(tcpputfiles tcpputfiles.cpp)
target_link_libraries(tcpputfiles PRIVATE project_public)

add_project_tool(fileserver fileserver.cpp)
target_link_libraries(fileserver PRIVATE project_public)

add_project_tool(tcpgetfiles tcpgetfiles.cpp)
target_link_libraries(tcpgetfiles PRIVATE project_public)

add_project_tool(dminingoracle dminingoracle.cpp)
target_link_libraries(dminingoracle PRIVATE project_public project_oracle)

add_project_tool(oracleping oracleping.cpp)
target_link_libraries(oracleping PRIVATE project_public project_oracle)

add_project_tool(xmltodb xmltodb.cpp)
target_link_libraries(xmltodb PRIVATE project_public project_oracle project_tools_common)

add_project_tool(deletetable deletetable.cpp)
target_link_libraries(deletetable PRIVATE project_public project_oracle)

add_project_tool(migratetable migratetable.cpp)
target_link_libraries(migratetable PRIVATE project_public project_oracle project_tools_common)

add_project_tool(syncref syncref.cpp)
target_link_libraries(syncref PRIVATE project_public project_oracle project_tools_common)

add_project_tool(syncinc syncinc.cpp)
target_link_libraries(syncinc PRIVATE project_public project_oracle project_tools_common)

add_project_tool(inetd inetd.cpp)
target_link_libraries(inetd PRIVATE project_public)

add_project_tool(rinetd rinetd.cpp)
target_link_libraries(rinetd PRIVATE project_public)

add_project_tool(rinetdin rinetdin.cpp)
target_link_libraries(rinetdin PRIVATE project_public)

add_project_tool(webserver webserver.cpp)
target_link_libraries(webserver PRIVATE project_public project_oracle pthread)
