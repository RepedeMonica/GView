include(type)
create_type(Archive)

find_package(bit7z CONFIG REQUIRED)
target_link_libraries(Archive PRIVATE bit7z::bit7z)