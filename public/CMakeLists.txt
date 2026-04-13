add_library(project_public STATIC
    _public.cpp
    project_config.cpp
)

target_include_directories(project_public
    PUBLIC
        ${PROJECT_SOURCE_DIR}/public
        /usr/local/include
        /usr/include/oracle/23/client64
)

set_target_properties(project_public PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/public
)

add_library(project_ftp STATIC
    ftplib.c
    _ftp.cpp
)

target_include_directories(project_ftp
    PUBLIC
        ${PROJECT_SOURCE_DIR}/public
)

target_link_libraries(project_ftp
    PUBLIC
        project_public
)

set_target_properties(project_ftp PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/public
)

add_library(project_oracle STATIC
    db/oracle/ocilib_wrapper.cpp
)

target_include_directories(project_oracle
    PUBLIC
        ${PROJECT_SOURCE_DIR}/public
        /usr/local/include
        /usr/include/oracle/23/client64
)

target_link_libraries(project_oracle
    PUBLIC
        project_public
        ocilib
        clntsh
)

set_target_properties(project_oracle PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/public
)
