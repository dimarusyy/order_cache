cmake_minimum_required(VERSION 4.00)
project(OrderCache LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# library
add_library(OrderCache STATIC 
	OrderCache.cpp
)
target_include_directories(OrderCache 
	PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_features(OrderCache 
	PUBLIC cxx_std_20
)

if(MSVC)
	target_compile_options(OrderCache PRIVATE /W4)
else()
	target_compile_options(OrderCache PRIVATE -Wall -Wextra -Wpedantic)
endif()

# tests
option(ORDERCACHE_BUILD_TESTS "Build OrderCache tests" OFF)
if(ORDERCACHE_BUILD_TESTS)
	enable_testing()
	add_executable(OrderCacheTest tests/OrderCacheTest.cpp)
	target_link_libraries(OrderCacheTest 
		PRIVATE OrderCache
	)
	
	if(MSVC)
		target_compile_options(OrderCacheTest PRIVATE /W4)
	else()
		target_compile_options(OrderCacheTest PRIVATE -Wall -Wextra -Wpedantic)
	endif()
	
	add_test(NAME OrderCacheTest 
		COMMAND OrderCacheTest
	)
endif()
