add_library(project_idc_common STATIC idcapp.cpp)

target_include_directories(project_idc_common
    PUBLIC
        ${PROJECT_SOURCE_DIR}/public
        ${PROJECT_SOURCE_DIR}/idc/cpp
)

target_link_libraries(project_idc_common
    PUBLIC
        project_public
        project_oracle
)

set_target_properties(project_idc_common PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/idc
)

function(add_project_idc target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/public ${PROJECT_SOURCE_DIR}/idc/cpp)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/idc)
endfunction()

add_project_idc(crtsurfdata crtsurfdata.cpp)
target_link_libraries(crtsurfdata PRIVATE project_public)

add_project_idc(obtcodetodb obtcodetodb.cpp)
target_link_libraries(obtcodetodb PRIVATE project_public project_oracle)

add_project_idc(obtmindtodb obtmindtodb.cpp)
target_link_libraries(obtmindtodb PRIVATE project_public project_oracle project_idc_common)
