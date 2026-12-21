add_library(ts6core STATIC
    query/queryresult.h
    query/command.h
    transport/itransport.h
    transport/webquerytransport.h
    transport/webquerytransport.cpp
    transport/sshtransport.h
    transport/sshtransport.cpp
)

target_include_directories(ts6core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ts6core PUBLIC Qt6::Core Qt6::Network)
