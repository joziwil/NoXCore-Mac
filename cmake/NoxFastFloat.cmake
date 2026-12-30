# fast_float (MIT): floating-point parsing, also where libc++ lacks floating-point std::from_chars.
include(FetchContent)
FetchContent_Declare(fast_float
    URL https://github.com/fastfloat/fast_float/releases/download/v9.0.2/fast_float.h
    URL_HASH SHA256=6bbb20a65cc84da14d3ab8e0b87085edbb93b38389b55648999be206522b4239
    DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_MakeAvailable(fast_float)
