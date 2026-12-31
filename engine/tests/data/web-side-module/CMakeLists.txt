# The main module of the side module check of the web, linked as the dynamic runtime of the web SDK is, with the side module among its files.
cmake_minimum_required(VERSION 4.0)
project(web-side-module LANGUAGES CXX)

include("${HAYLEN_MAIN_MODULE}")

add_executable(web-side-module Main.cpp)
target_compile_features(web-side-module PRIVATE cxx_std_20)
target_compile_options(web-side-module PRIVATE -fPIC -fwasm-exceptions -sSUPPORT_LONGJMP=wasm)
target_link_options(web-side-module PRIVATE -fwasm-exceptions -sSUPPORT_LONGJMP=wasm -sALLOW_MEMORY_GROWTH=1 "--embed-file=${SIDE_MODULE}@/part.so")
haylen_link_main_module(web-side-module PRIVATE "${EXPORTS}")
