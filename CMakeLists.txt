# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(zephyr_dynorunner)

function(add_dinorunner_core)
	set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/dinorunner/lib")
	set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/dinorunner/lib")
	set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/dinorunner/bin")
	add_subdirectory(third_party/dinorunner/dinorunner
		"${PROJECT_BINARY_DIR}/dinorunner" EXCLUDE_FROM_ALL)
endfunction()

add_dinorunner_core()
set_target_properties(dinorunner_shared PROPERTIES OUTPUT_NAME dinorunner_shared)
target_compile_options(dinorunner_static PRIVATE
	$<TARGET_PROPERTY:zephyr_interface,INTERFACE_COMPILE_OPTIONS>)

target_sources(app PRIVATE src/main.c src/game_renderer.c)
target_link_libraries(app PRIVATE dinorunner::dinorunner_static)