add_library(ts6core STATIC
    query/queryresult.h
    query/command.h
    query/commandregistry.h
    query/commandregistry.cpp
    session/connectionprofile.h
    session/connectionprofile.cpp
    session/secretprotect.h
    session/secretprotect.cpp
    session/querysession.h
    session/querysession.cpp
    transport/itransport.h
    transport/webquerytransport.h
    transport/webquerytransport.cpp
    transport/sshtransport.h
    transport/sshtransport.cpp
    transport/transportworker.h
    transport/transportworker.cpp
    transport/filetransfer.h
    transport/filetransfer.cpp
)

target_include_directories(ts6core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ts6core PUBLIC Qt6::Core Qt6::Network)
if(WIN32)
    target_link_libraries(ts6core PRIVATE crypt32) # DPAPI CryptProtectData
endif()
