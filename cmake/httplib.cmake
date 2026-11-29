include(FetchContent)

# cpp-httplib: single-header HTTP server/client. We only need httplib.h, so fetch just that file
# (no OpenSSL/zlib/brotli; the API is served over plain HTTP behind the Vite dev proxy).
FetchContent_Declare(httplib
    URL      https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.20.1/httplib.h
    URL_HASH SHA256=7d3f813d05dad23b9c66eb6d9c1ff3d66f6acfaf6e5900ce960f7990e78079ea
    DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_MakeAvailable(httplib)

add_library(httplib INTERFACE)

target_include_directories(httplib
    INTERFACE
        ${httplib_SOURCE_DIR}
)

target_link_libraries(httplib
    INTERFACE
        Ws2_32
)
