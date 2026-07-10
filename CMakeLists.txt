cmake_minimum_required(VERSION 3.20)
project(SpragueGrundyOptimizer LANGUAGES CXX)

# Force C++20 Standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Set Default Build Type to Release if not specified
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    message(STATUS "Setting build type to 'Release' as none was specified.")
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

# Enable Link Time Optimization / Interprocedural Optimization (LTO/IPO)
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported LANGUAGES CXX)
if(ipo_supported)
    message(STATUS "LTO/IPO is supported and enabled.")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
else()
    message(STATUS "LTO/IPO is NOT supported by the compiler.")
endif()

# --- Fetch Google Benchmark Dependency ---
include(FetchContent)

# Disable unnecessary benchmark components to speed up configuration and build
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "Disable benchmark testing" FORCE)
set(BENCHMARK_ENABLE_EXCEPTIONS ON CACHE BOOL "Enable benchmark exceptions" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "Disable benchmark installation" FORCE)
set(BENCHMARK_DOWNLOAD_DEPENDENCIES ON CACHE BOOL "Enable downloading dependencies" FORCE)

message(STATUS "Fetching Google Benchmark...")
FetchContent_Declare(
    benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG        v1.8.3
)
FetchContent_MakeAvailable(benchmark)

# --- Targets and Build Options ---

# Define the benchmarking executable
add_executable(sg_benchmarks benchmark_solver.cpp)

# Include directories
target_include_directories(sg_benchmarks PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Compile Definitions (Ensure NDEBUG is set for Release to strip asserts)
target_compile_definitions(sg_benchmarks PRIVATE NDEBUG)

# Compiler-specific Aggressive Performance Tuning (HFT/Low-Latency)
if(MSVC)
    target_compile_options(sg_benchmarks PRIVATE
        /O2             # Maximize speed
        /Ob3            # Aggressive inlining (available in newer MSVC)
        /Oi             # Enable intrinsic functions
        /Ot             # Favor fast code
        /GF             # Eliminate duplicate strings
        /Gy             # Function-level linking
        /Gw             # Optimize global data
        /arch:AVX2      # Target modern CPU architectures (alternative to -march=native on MSVC)
    )
    target_link_options(sg_benchmarks PRIVATE
        /OPT:REF        # Eliminate unused functions
        /OPT:ICF        # Perform identical COMDAT folding
    )
else()
    # GCC or Clang
    target_compile_options(sg_benchmarks PRIVATE
        -O3                       # Aggressive optimization
        -march=native             # Target the host machine CPU instructions
        -ffast-math               # Enable math optimizations (reassociation, reciprocal, etc.)
        -funroll-loops            # Unroll loops to minimize branch overhead
        -fomit-frame-pointer      # Use frame pointer register for general purpose
        -fno-semantic-interposition # Optimize dynamic linking symbols lookup
        -fstrict-aliasing         # Assume strict pointer aliasing rules
    )
endif()

# Link Google Benchmark
target_link_libraries(sg_benchmarks PRIVATE benchmark::benchmark)
