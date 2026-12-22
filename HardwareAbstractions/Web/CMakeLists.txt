add_library(EmbeddedIOServicesWeb STATIC
    src/WebCommunicationService.cpp
    src/WebUSBHostService.cpp
    src/WebTimerService.cpp)
target_include_directories(EmbeddedIOServicesWeb PUBLIC include)
target_link_libraries(EmbeddedIOServicesWeb PUBLIC EmbeddedIOServices)
target_compile_features(EmbeddedIOServicesWeb PUBLIC cxx_std_17)
