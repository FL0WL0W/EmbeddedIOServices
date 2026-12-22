add_library(EmbeddedIOServicesGSUSB STATIC
    src/CANService_GSUSB.cpp
    src/CommunicationService_GSUSB.cpp)
target_include_directories(EmbeddedIOServicesGSUSB PUBLIC include)
target_link_libraries(EmbeddedIOServicesGSUSB PUBLIC EmbeddedIOServices)
target_compile_features(EmbeddedIOServicesGSUSB PUBLIC cxx_std_17)
