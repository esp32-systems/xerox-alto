# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   The PC version : source/shared/runtime, with SDL 3.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       A file in source/ here is used instead of the one with its name there, or as well.
#
cmake_minimum_required(VERSION 3.13)
project(runtime C)
set(WINDOW_TITLE "Xerox Alto")
if (NOT EXISTS ${ROOTDIR}/shared/environment/parts.cmake)
    execute_process(COMMAND git submodule update --init source/shared WORKING_DIRECTORY ${ROOTDIR}/..)
endif()
include(${ROOTDIR}/shared/runtime/runtime.cmake)
#
#       Each microinstruction ends with a jump to the next one's code. GCC would share those jumps, and then none could be predicted.
#
set_source_files_properties(${LIBDIR}/altocpu/src/altocpu_run.c PROPERTIES COMPILE_OPTIONS "-fno-crossjumping;-fno-gcse;-fno-reorder-blocks-and-partition")
