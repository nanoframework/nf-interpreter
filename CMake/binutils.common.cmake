#
# Copyright (c) .NET Foundation and Contributors
# See LICENSE file in the project root for full license information.
#

# set compile definitions that are common to all builds/targets
# BUILD_TARGET target name building (either nanoBooter or nanoCLR)
# optional TARGET target name to set compiler definitions 
macro(nf_common_compiler_definitions) 

    # parse arguments
    cmake_parse_arguments(NFCCF "" "BUILD_TARGET;TARGET" "" ${ARGN})

    if(NOT NFCCF_BUILD_TARGET OR "${NFCCF_BUILD_TARGET}" STREQUAL "")
        message(FATAL_ERROR "Need to set BUILD_TARGET argument when calling nf_common_compiler_definitions()")
    endif()
   
    if(NOT NFCCF_TARGET OR "${NFCCF_TARGET}" STREQUAL "")
        message(AUTHOR_WARNING "No TARGET argument specified when calling nf_common_compiler_definitions(), defaulting to '${BUILD_TARGET}'")
        set(NFCCF_TARGET ${NFCCF_BUILD_TARGET})
    endif()

    # set define according to target
    string(FIND ${NFCCF_BUILD_TARGET} ${NANOBOOTER_PROJECT_NAME} BOOTER_INDEX)
    string(FIND ${NFCCF_BUILD_TARGET} ${NANOCLR_PROJECT_NAME} CLR_INDEX)
    
    if(${BOOTER_INDEX} EQUAL 0)

        # set global define for nanoBooter
        target_compile_definitions(${NFCCF_TARGET} PUBLIC -DI_AM_NANOBOOTER )

        # add global defines for nanoBooter
        foreach(DEFINITION ${BOOTER_EXTRA_COMPILE_DEFINITIONS})
            target_compile_definitions(${NFCCF_TARGET} PUBLIC ${DEFINITION})
        endforeach()
        
    elseif(${CLR_INDEX} EQUAL 0)
    
        # set global define for nanoCLR
        target_compile_definitions(${NFCCF_TARGET} PUBLIC -DI_AM_NANOCLR)
        
        # add global defines for nanoCLR
        foreach(DEFINITION ${CLR_EXTRA_COMPILE_DEFINITIONS})
            target_compile_definitions(${NFCCF_TARGET} PUBLIC ${DEFINITION})
        endforeach()
    
    else()
        message(FATAL_ERROR "\n\n Build target name '${NFCCF_BUILD_TARGET}' is not any of the expected ones: '${NANOBOOTER_PROJECT_NAME}' or '${NANOCLR_PROJECT_NAME}'")
    endif()

    # build types that have debugging capabilities AND are NOT RTM have to have the define 'NANOCLR_ENABLE_SOURCELEVELDEBUGGING'
    if((NOT NF_BUILD_RTM) AND NF_FEATURE_DEBUGGER)
        target_compile_definitions(${NFCCF_TARGET} PUBLIC -DNANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    endif()

    # set compiler definition for using Application Domains feature
    if(NF_FEATURE_USE_APPDOMAINS)
        target_compile_definitions(${NFCCF_TARGET} PUBLIC -DNANOCLR_USE_APPDOMAINS)
    endif()

    # set definition for Wire Protocol trace mask
    target_compile_definitions(${NFCCF_TARGET} PUBLIC -DTRACE_MASK=${WP_TRACE_MASK})

    # set compiler definition regarding inclusion of trace messages and checks on CLR
    if(NF_CLR_NO_TRACE)
        target_compile_definitions(${NFCCF_TARGET} PUBLIC -DPLATFORM_NO_CLR_TRACE=1)
    endif()

    # set compiler definition regarding CLR IL inlining
    if(NF_CLR_NO_IL_INLINE)
        target_compile_definitions(${NFCCF_TARGET} PUBLIC -DNANOCLR_NO_IL_INLINE=1)
    endif()

    # set compiler definition for implementing (or not) TRACE to stdio
    if(NF_TRACE_TO_STDIO)
        target_compile_definitions(${NFCCF_TARGET} PUBLIC -DNF_TRACE_TO_STDIO)
    endif()

endmacro()

# Add packages that are common to ALL builds
# To be called from target CMakeList.txt
macro(nf_add_common_packages)

    find_package(WireProtocol REQUIRED QUIET)
    find_package(NF_NativeAssemblies REQUIRED QUIET)
    find_package(NF_CoreCLR REQUIRED QUIET)
    find_package(NF_HALCore REQUIRED QUIET)

    if(NF_FEATURE_DEBUGGER)
        find_package(NF_Debugger REQUIRED QUIET)
        find_package(NF_Diagnostics REQUIRED QUIET)
    endif()

endmacro()

# Add common dependencies to a specific CMake target
# To be called from target CMakeList.txt
macro(nf_add_common_dependencies target)

    configure_file(${BASE_PATH_FOR_CLASS_LIBRARIES_MODULES}/target_platform.h.in
                   ${CMAKE_BINARY_DIR}/targets/${RTOS}/${TARGET_VENDOR}/${TARGET_BOARD}/target_platform.h @ONLY)

    # dependencies specific to nanoBooter
    if("${target}" STREQUAL "${NANOBOOTER_PROJECT_NAME}")

    endif()

    # dependencies specific to nanoCLR
    if("${target}" STREQUAL "${NANOCLR_PROJECT_NAME}")
        
    endif()

endmacro()

# Add common include directories to a specific CMake target
# To be called from target CMakeList.txt
macro(nf_add_common_include_directories target)

    target_include_directories(${target}.elf PUBLIC
        
        # target path (both source and binary)
        ${CMAKE_CURRENT_BINARY_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
        # target common path
        ${CMAKE_CURRENT_SOURCE_DIR}/common

        # path for CMake target (both source and binary)
        ${CMAKE_CURRENT_BINARY_DIR}/${target}
        ${CMAKE_CURRENT_SOURCE_DIR}/${target}
        
        ${NF_HALCore_INCLUDE_DIRS}
    )

    # includes specific to nanoBooter
    if(${target} STREQUAL ${NANOBOOTER_PROJECT_NAME})

        target_include_directories(${target}.elf PUBLIC
            ${WireProtocol_INCLUDE_DIRS}
            ${CMAKE_BINARY_DIR}/targets/${RTOS}/${TARGET_BOARD}/nanoBooter
            ${CMAKE_SOURCE_DIR}/src/PAL/Include
            ${CMAKE_SOURCE_DIR}/src/DeviceInterfaces/Networking.Sntp
        )

    endif()

    # includes specific to nanoCLR
    if(${target} STREQUAL ${NANOCLR_PROJECT_NAME})

        target_include_directories(${target}.elf PUBLIC

            # directories for nanoFramework libraries
            ${NF_Diagnostics_INCLUDE_DIRS}
            ${Graphics_Includes}
        )

    endif()


endmacro()

# Add common target sources to a specific CMake target
# To be called from target CMakeList.txt
# mandatory TARGET parameter to set the target
# optional EXTRA_LIBRARIES with extra libraries to be included in the target build
macro(nf_add_common_sources)

    # parse arguments
    cmake_parse_arguments(
        NFACS 
        "" 
        "TARGET" 
        "EXTRA_LIBRARIES" 
        ${ARGN})

    target_sources(${NFACS_TARGET}.elf PUBLIC
    
        ${CMAKE_CURRENT_SOURCE_DIR}/target_common.c
        ${CMAKE_CURRENT_SOURCE_DIR}/target_BlockStorage.c
        ${CMAKE_SOURCE_DIR}/src/PAL/BlockStorage/nanoPAL_BlockStorage.c
        ${COMMON_PROJECT_SOURCES}
        ${NF_HALCore_SOURCES}
    )

    # sources specific to nanoBooter
    if(${NFACS_TARGET} STREQUAL ${NANOBOOTER_PROJECT_NAME})

        target_sources(${NFACS_TARGET}.elf PUBLIC
            ${NANOBOOTER_PROJECT_SOURCES}
            ${WireProtocol_SOURCES}
        )

        # include configuration manager file
        if(NF_FEATURE_HAS_CONFIG_BLOCK)
            # feature enabled, full support
            target_sources(${NFACS_TARGET}.elf PUBLIC
                ${CMAKE_SOURCE_DIR}/src/HAL/nanoHAL_ConfigurationManager.c)

        else()
            # feature disabled, stubs only
            target_sources(${NFACS_TARGET}.elf PUBLIC
                ${CMAKE_SOURCE_DIR}/src/HAL/nanoHAL_ConfigurationManager_stubs.c)

        endif()

    endif()

    # sources specific to nanoCLR
    if(${NFACS_TARGET} STREQUAL ${NANOCLR_PROJECT_NAME})

        target_link_libraries(${NFACS_TARGET}.elf
            nano::NF_CoreCLR
            nano::NF_NativeAssemblies
            nano::WireProtocol
            
            ${NFACS_EXTRA_LIBRARIES}
        )

        if(NF_FEATURE_DEBUGGER)

            target_link_libraries(${NFACS_TARGET}.elf
                nano::NF_Debugger
            )

        endif()  

        target_sources(${NFACS_TARGET}.elf PUBLIC

            ${NANOCLR_PROJECT_SOURCES}

            # sources for nanoFramework libraries
            ${Graphics_Sources}
        )

        # include storage operation support, if feature is enabled
        if(NF_FEATURE_HAS_ACCESSIBLE_STORAGE)
            target_sources(${NFACS_TARGET}.elf PUBLIC
                ${CMAKE_SOURCE_DIR}/src/HAL/nanoHAL_StorageOperation.cpp)
        endif()

    endif()

endmacro()

# generates a UF2 image from a binary file for RP2040/RP2350 targets
# uses the bin2uf2 C# tool (requires dotnet SDK)
# NOTE: The RP2040 ROM UF2 bootloader does not flash data after address gaps.
# bin2uf2 --merge automatically pads gaps with 0xFF to produce a continuous image.
function(nf_generate_uf2_package file1 address1 file2 address2 familyid outputfilename)

    add_custom_command(

        TARGET ${NANOCLR_PROJECT_NAME}.elf POST_BUILD

        COMMAND dotnet run --project ${CMAKE_SOURCE_DIR}/CMake/Scripts/bin2uf2
            -- --merge "${outputfilename}" "${familyid}"
            "${file1}" "${address1}"
            "${file2}" "${address2}"

        COMMENT "Generating combined UF2 image for RP2040/RP2350 (gap-free)"
    )

    # need to add a dependency of NANOCLR to NANOBOOTER because UF2 gen needs bin outputs of both targets
    add_dependencies(${NANOCLR_PROJECT_NAME}.elf ${NANOBOOTER_PROJECT_NAME}.elf)

endfunction()

function(nf_generate_dfu_package file1 address1 file2 address2 outputfilename)

    add_custom_command(
            
        TARGET ${NANOCLR_PROJECT_NAME}.elf POST_BUILD

        COMMAND ${TOOL_HEX2DFU_PREFIX}/hex2dfu 

        -b="${file1}" -a="${address1}"
        -b="${file2}" -a="${address2}"
        -o="${outputfilename}"

        WORKING_DIRECTORY ${TOOL_HEX2DFU_PREFIX} 

        COMMENT "exporting bin files to DFU image" 
    )

    # need to add a dependency of NANOCLR to NANOBOOTER because DFU util needs bin outputs of both targets
    # unless the target has MCUboot enabled
    if(NOT NF_FEATURE_HAS_MCUBOOT)
        add_dependencies(${NANOCLR_PROJECT_NAME}.elf ${NANOBOOTER_PROJECT_NAME}.elf)
    endif()

endfunction()

# generates a DFU package with a single binary image
# (used for the MCUboot bootloader, which is packaged on its own)
function(nf_generate_single_dfu_package target file address outputfilename)

    add_custom_command(

        TARGET ${target} POST_BUILD

        COMMAND ${TOOL_HEX2DFU_PREFIX}/hex2dfu

        -b="${file}" -a="${address}"
        -o="${outputfilename}"

        WORKING_DIRECTORY ${TOOL_HEX2DFU_PREFIX}

        COMMENT "exporting bin file to DFU image"
    )

endfunction()

function(nf_generate_hex_package file1 file2 outputfilename)

    add_custom_command(
            
        TARGET ${NANOCLR_PROJECT_NAME}.elf POST_BUILD

        COMMAND ${TOOL_SRECORD_PREFIX}/srec_cat

        "${file1}" -Intel
        "${file2}" -Intel
        -o "${outputfilename}" -Intel
        -line-length=44

        WORKING_DIRECTORY ${TOOL_SRECORD_PREFIX} 

        COMMENT "exporting hex files to one hex file" 
    )

    # need to add a dependency of NANOCLR to NANOBOOTER because SRECORD util needs hex outputs of both targets
    # MCUboot targets have no nanoBooter, so skip this dependency
    if(NOT NF_FEATURE_HAS_MCUBOOT)
        add_dependencies(${NANOCLR_PROJECT_NAME}.elf ${NANOBOOTER_PROJECT_NAME}.elf)
    endif()

endfunction()

# generates a binary file with nanoBooter + nanoCLR at the proper addresses
# ready to be drag & drop on targets that feature DAPLink
function(nf_generate_bin_package file1 file2 offset outputfilename)

    add_custom_command(

        TARGET ${NANOCLR_PROJECT_NAME}.elf POST_BUILD

        COMMAND ${TOOL_SRECORD_PREFIX}/srec_cat

        ${file1} -Binary
        ${file2} -Binary -offset 0x${offset}
        -o ${outputfilename} -Binary

        WORKING_DIRECTORY ${TOOL_SRECORD_PREFIX}

        BYPRODUCTS ${CMAKE_BINARY_DIR}/${outputfilename}

        COMMENT "exporting hex files to one binary file" 
    )

    # need to add a dependency of NANOCLR to NANOBOOTER because SRECORD util needs hex outputs of both targets
    # MCUboot targets have no nanoBooter, so skip this dependency
    if(NOT NF_FEATURE_HAS_MCUBOOT)
        add_dependencies(${NANOCLR_PROJECT_NAME}.elf ${NANOBOOTER_PROJECT_NAME}.elf)
    endif()

endfunction()

############################################################################################
# Extract the value of a #define from a C/C++ header and evaluate it as a CMake integer,
# so build-system numbers (flash addresses, sizes) can be derived from the same header the
# firmware itself compiles against instead of being retyped into CMake by hand.
function(nf_extract_define_from_header header_file define_name out_var)

    if(NOT EXISTS "${header_file}")
        message(FATAL_ERROR "nf_extract_define_from_header: '${header_file}' does not exist")
    endif()

    file(STRINGS "${header_file}" matched_lines REGEX "^[ \t]*#define[ \t]+${define_name}[ \t]+")

    list(LENGTH matched_lines matched_count)
    if(matched_count EQUAL 0)
        message(FATAL_ERROR "nf_extract_define_from_header: '${define_name}' not found in '${header_file}'")
    endif()

    # use the last match: if the macro is guarded by #ifndef/#define fallback pairs, the
    # active (non-fallback) definition is conventionally the last one in these headers
    list(GET matched_lines -1 matched_line)

    string(REGEX REPLACE "^[ \t]*#define[ \t]+${define_name}[ \t]+(.*)$" "\\1" value_expr "${matched_line}")

    # strip trailing line comments and unsigned-literal suffixes
    string(REGEX REPLACE "//.*$" "" value_expr "${value_expr}")
    string(REGEX REPLACE "[Uu]" "" value_expr "${value_expr}")
    string(STRIP "${value_expr}" value_expr)

    math(EXPR value "${value_expr}" OUTPUT_FORMAT HEXADECIMAL)
    set(${out_var} "${value}" PARENT_SCOPE)

endfunction()

function(nf_generate_build_output_files target)

    # need to remove the .elf suffix from target name
    string(FIND ${target} "." TARGET_EXTENSION_DOT_INDEX)
    string(SUBSTRING ${target} 0 ${TARGET_EXTENSION_DOT_INDEX} TARGET_SHORT)

    set(TARGET_HEX_FILE ${CMAKE_BINARY_DIR}/${TARGET_SHORT}.hex)
    set(TARGET_BIN_FILE ${CMAKE_BINARY_DIR}/${TARGET_SHORT}.bin)
    set(TARGET_DUMP_FILE ${CMAKE_BINARY_DIR}/${TARGET_SHORT}.lst)

    if(CMAKE_BUILD_TYPE MATCHES "Release" OR CMAKE_BUILD_TYPE MATCHES "MinSizeRel")

        add_custom_command(TARGET ${TARGET_SHORT}.elf POST_BUILD
            # copy target image to other formats
            COMMAND ${CMAKE_OBJCOPY} $<TARGET_FILE:${TARGET_SHORT}.elf> ${CMAKE_BINARY_DIR}/${TARGET_SHORT}.elf
            COMMAND ${CMAKE_OBJCOPY} -Oihex $<TARGET_FILE:${TARGET_SHORT}.elf> ${TARGET_HEX_FILE}
            COMMAND ${CMAKE_OBJCOPY} -Obinary $<TARGET_FILE:${TARGET_SHORT}.elf> ${TARGET_BIN_FILE}

            BYPRODUCTS 
                ${TARGET_HEX_FILE} 
                ${TARGET_BIN_FILE}

            COMMENT "Generate ${TARGET_SHORT} HEX and BIN files for deployment")

    else()

        add_custom_command(TARGET ${TARGET_SHORT}.elf POST_BUILD
                # copy target image to other formats
                COMMAND ${CMAKE_OBJCOPY} -Oihex $<TARGET_FILE:${TARGET_SHORT}.elf> ${TARGET_HEX_FILE}
                COMMAND ${CMAKE_OBJCOPY} -Obinary $<TARGET_FILE:${TARGET_SHORT}.elf> ${TARGET_BIN_FILE}

                # copy target file to build folder (this is only useful for debugging in VS Code because of path in launch.json)
                COMMAND ${CMAKE_OBJCOPY} $<TARGET_FILE:${TARGET_SHORT}.elf> ${CMAKE_BINARY_DIR}/${TARGET_SHORT}.elf

                # dump target image as source code listing 
                # ONLY when DEBUG info is available, this is on 'Debug' and 'RelWithDebInfo'
                COMMAND ${CMAKE_OBJDUMP} -d -EL -S $<TARGET_FILE:${TARGET_SHORT}.elf> > ${TARGET_DUMP_FILE}

                COMMENT "Generate ${TARGET_SHORT} HEX and BIN files for deployment, LST file for debug")

    endif()
        
    # add this to print the size of the output targets
    nf_print_target_size(${target})

endfunction()

# MCUboot targets: signs the nanoCLR binary with mcusign, so MCUboot can validate it, into nanoCLR.signed.bin and
# regenerates the HEX from it as nanoCLR.signed.hex. The unsigned nanoCLR.bin and nanoCLR.hex are removed, so every
# nanoCLR file of the build is signed and says so.
# Must be called after nf_generate_build_output_files() for nanoCLR, from the target CMakeLists.txt (the flash layout
# header is read from the target MCUboot folder).
function(nf_sign_nanoclr_image)

    if(NOT DEFINED NF_MCUBOOT_SLOT_SIZE OR "${NF_MCUBOOT_SLOT_SIZE}" STREQUAL "")
        message(FATAL_ERROR "NF_MCUBOOT_SLOT_SIZE must be set when NF_FEATURE_HAS_MCUBOOT is enabled")
    endif()

    if(NOT DEFINED NF_MCUBOOT_SIGNING_KEY OR "${NF_MCUBOOT_SIGNING_KEY}" STREQUAL "")
        message(FATAL_ERROR "NF_MCUBOOT_SIGNING_KEY must be set when NF_FEATURE_HAS_MCUBOOT is enabled")
    endif()

    find_program(DOTNET_EXECUTABLE dotnet)
    if(NOT DOTNET_EXECUTABLE)
        message(FATAL_ERROR "dotnet not found. Install the .NET 10 SDK to sign MCUboot images.")
    endif()

    # mcusign is a .NET local tool, pinned in .config/dotnet-tools.json
    execute_process(
        COMMAND ${DOTNET_EXECUTABLE} tool restore
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        RESULT_VARIABLE TOOL_RESTORE_RESULT
        OUTPUT_VARIABLE TOOL_RESTORE_OUTPUT
        ERROR_VARIABLE TOOL_RESTORE_OUTPUT)
    if(NOT TOOL_RESTORE_RESULT EQUAL 0)
        message(FATAL_ERROR "'dotnet tool restore' failed:\n${TOOL_RESTORE_OUTPUT}")
    endif()

    # signing runs from the source directory, so a relative key path has to be resolved before
    get_filename_component(NANOCLR_SIGNING_KEY "${NF_MCUBOOT_SIGNING_KEY}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}")

    set(NANOCLR_BIN_FILE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.bin)
    set(NANOCLR_HEX_FILE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.hex)
    set(NANOCLR_SIGNED_BIN_FILE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.signed.bin)
    set(NANOCLR_SIGNED_HEX_FILE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.signed.hex)

    # nanoCLR version in MCUboot format maj.min.rev+build
    set(NF_NANOCLR_SIGNED_IMAGE_VERSION
        "${NANOCLR_VERSION_MAJOR}.${NANOCLR_VERSION_MINOR}.${NANOCLR_VERSION_BUILD}+${NANOCLR_VERSION_REVISION}")

    # Sign the binary into the .signed.bin file then remove the unsigned one
    add_custom_command(TARGET ${NANOCLR_PROJECT_NAME}.elf POST_BUILD
        COMMAND ${DOTNET_EXECUTABLE} tool run mcusign sign
            --key "${NANOCLR_SIGNING_KEY}"
            --align 4
            --version "${NF_NANOCLR_SIGNED_IMAGE_VERSION}"
            --header-size "${NF_MCUBOOT_HEADER_SIZE}"
            --pad-header
            --slot-size "${NF_MCUBOOT_SLOT_SIZE}"
            "${NANOCLR_BIN_FILE}"
            "${NANOCLR_SIGNED_BIN_FILE}"
        COMMAND ${CMAKE_COMMAND} -E remove -f "${NANOCLR_BIN_FILE}"

        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Sign nanoCLR binary with mcusign (MCUboot)")

    # Regenerate the HEX from the now-signed binary, rebased to image 0's primary slot base address.
    set(MCUBOOT_IMG0_FLASH_LAYOUT_HEADER ${CMAKE_CURRENT_SOURCE_DIR}/MCUboot/mcuboot_flash_layout.h)
    nf_extract_define_from_header(${MCUBOOT_IMG0_FLASH_LAYOUT_HEADER} NF_MCUBOOT_SLOT_IMG0_PRI_OFF NF_MCUBOOT_IMG0_PRI_SLOT_OFFSET)

    add_custom_command(TARGET ${NANOCLR_PROJECT_NAME}.elf POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -I binary -O ihex --change-addresses ${NF_MCUBOOT_IMG0_PRI_SLOT_OFFSET}
            "${NANOCLR_SIGNED_BIN_FILE}" "${NANOCLR_SIGNED_HEX_FILE}"
        COMMAND ${CMAKE_COMMAND} -E remove -f "${NANOCLR_HEX_FILE}"

        COMMENT "Regenerate nanoCLR HEX from the signed binary (MCUboot)")

endfunction()


#######################################################################################################################################
# this function sets the linker options AND a specific linker file (full path and name, including extension)
function(nf_set_linker_options_and_file target linker_file_name)

    get_target_property(TARGET_LD_FLAGS ${target} LINK_FLAGS)
    if(TARGET_LD_FLAGS)
        set(TARGET_LD_FLAGS "-T${linker_file_name} ${TARGET_LD_FLAGS}")
    else()
        set(TARGET_LD_FLAGS "-T${linker_file_name}")
    endif()
    set_target_properties(${target} PROPERTIES LINK_FLAGS ${TARGET_LD_FLAGS})

endfunction()

# check if a directory exists
# going through the directory to find if it's not empty takes a lot of time because it sweeps all files
# simplifying this now to speed up local builds
macro(nf_directory_exists_not_empty path pathExists)

    if(IS_DIRECTORY "${path}")
        set(${pathExists} TRUE)
    else()
        set(${pathExists} FALSE)
    endif()

endmacro()

# define the base path for the library modules
macro(nf_set_base_path_for_libraries_modules path)
    set(BASE_PATH_FOR_CLASS_LIBRARIES_MODULES ${path})
endmacro()

# TARGET parameter to set the target that's setting them for
# optional EXTRA_LINKMAP_PROPERTIES with extra properties to add to the link map
macro(nf_set_link_map)

    # parse arguments
    cmake_parse_arguments(NFSLM "" "TARGET;EXTRA_LINKMAP_PROPERTIES" "" ${ARGN})
    
    if(NOT NFSLM_TARGET OR "${NFSLM_TARGET}" STREQUAL "")
        message(FATAL_ERROR "Need to set TARGET argument when calling nf_set_link_map()")
    endif()

    # need to remove the .elf suffix from target name
    string(FIND ${NFSLM_TARGET} "." TARGET_EXTENSION_DOT_INDEX)
    string(SUBSTRING ${NFSLM_TARGET} 0 ${TARGET_EXTENSION_DOT_INDEX} TARGET_SHORT)
    
    # add linker flags to generate map file
    set_property(TARGET ${TARGET_SHORT}.elf APPEND_STRING PROPERTY LINK_FLAGS " -Wl,-Map=${CMAKE_BINARY_DIR}/${TARGET_SHORT}.map${NFSLM_EXTRA_LINKMAP_PROPERTIES}")

endmacro()

# macro to include libraries in build
# to be called from the various gcc_options modules
# TARGET parameter with target building 
macro(nf_include_libraries_in_build target)
    
    # find out which build target
    string(FIND ${target} ${NANOBOOTER_PROJECT_NAME} BOOTER_INDEX)
    string(FIND ${target} ${NANOCLR_PROJECT_NAME} CLR_INDEX)
    
    if(${BOOTER_INDEX} EQUAL 0)
        # no libs in nanoBooter
    elseif(${CLR_INDEX} EQUAL 0)

        # these are always present
        set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS " -Wl,--whole-archive -L${CMAKE_CURRENT_BINARY_DIR} -lNF_CoreCLR -Wl,--no-whole-archive ")
        set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS " -Wl,--whole-archive -L${CMAKE_CURRENT_BINARY_DIR} -lNF_NativeAssemblies -Wl,--no-whole-archive ")
        set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS " -Wl,--whole-archive -L${CMAKE_CURRENT_BINARY_DIR} -lWireProtocol -Wl,--no-whole-archive ")
        
        # these are dependent on the feature being enabled
        if(USE_NETWORKING_OPTION)
            set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS " -Wl,--whole-archive -L${CMAKE_CURRENT_BINARY_DIR} -lNF_Network -Wl,--no-whole-archive ")
        endif()

        if(NF_FEATURE_DEBUGGER)
            set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS " -Wl,--whole-archive -L${CMAKE_CURRENT_BINARY_DIR} -lNF_Debugger -Wl,--no-whole-archive ")
        endif()

        # this one has to be at the very end of the list to keep the linker happy
        set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS " -Wl,--whole-archive -lgcc -Wl,--no-whole-archive ")

    endif()

endmacro()

# macro to setup the build for a target
# optional HAS_NANOBOOTER specifing if the target implements nanoBooter
# BOOTER_LINKER_FILE with the path to the linker file for nanoBooter (if the target has it)
# mandatory CLR_LINKER_FILE with the path to the linker file for nanoCLR
# optional BOOTER_EXTRA_SOURCE_FILES with paths to extra files to be added to the nanoBooter build target
# optional CLR_EXTRA_SOURCE_FILES with paths to extra files to be added to the nanoCLR build target
# optional BOOTER_EXTRA_COMPILE_DEFINITIONS extra nanoBooter compile definitions to pass to nf_set_compile_definitions() 
# optional CLR_EXTRA_COMPILE_DEFINITIONS extra nanoCLR compile definitions to pass to nf_set_compile_definitions() 
# optional BOOTER_EXTRA_COMPILE_OPTIONS extra nanoBooter compile options to pass to nf_set_compile_options() 
# optional CLR_EXTRA_COMPILE_OPTIONS extra nanoCLR compile options to pass to nf_set_compile_options() 
# optional BOOTER_EXTRA_LINKMAP_PROPERTIES extra nanoBooter link map properties to pass to nf_set_link_map() 
# optional CLR_EXTRA_LINKMAP_PROPERTIES extra nanoCLR link map properties to pass to nf_set_link_map()
# optional BOOTER_EXTRA_LINK_FLAGS extra nanoBooter link flags to pass to nf_set_link_options() 
# optional CLR_EXTRA_LINK_FLAGS extra nanoCLR link flags to pass to nf_set_link_options() 
macro(nf_setup_target_build_common)

    # parse arguments
    cmake_parse_arguments(
        NFSTBC 
        "HAS_NANOBOOTER" 
        "BOOTER_LINKER_FILE;CLR_LINKER_FILE;BOOTER_EXTRA_LINKMAP_PROPERTIES;CLR_EXTRA_LINKMAP_PROPERTIES" 
        "BOOTER_EXTRA_COMPILE_DEFINITIONS;CLR_EXTRA_COMPILE_DEFINITIONS;BOOTER_EXTRA_COMPILE_OPTIONS;CLR_EXTRA_COMPILE_OPTIONS;BOOTER_EXTRA_LINK_FLAGS;CLR_EXTRA_LINK_FLAGS;BOOTER_EXTRA_SOURCE_FILES;CLR_EXTRA_SOURCE_FILES;BOOTER_EXTRA_LIBRARIES;CLR_EXTRA_LIBRARIES" 
        ${ARGN})

    if(NOT NFSTBC_HAS_NANOBOOTER 
        AND (BOOTER_EXTRA_SOURCE_FILES OR BOOTER_EXTRA_COMPILE_DEFINITIONS OR BOOTER_EXTRA_LINKMAP_PROPERTIES))
        message(FATAL_ERROR "Add files/options for booter without setting HAS_NANOBOOTER argument when calling nf_setup_target_build()")
    endif()

    # MCUboot and nanoBooter are mutually exclusive bootloaders.
    # If both are enabled, the configuration is invalid — stop the build with a clear message.
    if(NF_FEATURE_HAS_MCUBOOT AND NFSTBC_HAS_NANOBOOTER)
        message(FATAL_ERROR
            "\nConfiguration error: MCUboot (CONFIG_NF_FEATURE_HAS_MCUBOOT) and nanoBooter (HAS_NANOBOOTER) "
            "cannot both be active for the same target. They are mutually exclusive bootloaders.\n"
            "Fix: either disable CONFIG_NF_FEATURE_HAS_MCUBOOT in the target's defconfig, "
            "or remove HAS_NANOBOOTER from the nf_setup_target_build() call in the target's CMakeLists.txt.\n")
    endif()

    if(NFSTBC_HAS_NANOBOOTER AND (NOT NFSTBC_BOOTER_LINKER_FILE OR "${NFSTBC_BOOTER_LINKER_FILE}" STREQUAL ""))
        message(FATAL_ERROR "Need to provide BOOTER_LINKER_FILE argument when target has HAS_NANOBOOTER defined")
    endif()
    
    if(NOT NFSTBC_CLR_LINKER_FILE OR "${NFSTBC_CLR_LINKER_FILE}" STREQUAL "")
        message(FATAL_ERROR "Need to provide CLR_LINKER_FILE argument")
    endif()

    # store these so they can be used to add the compiler definitions globally
    set(BOOTER_EXTRA_COMPILE_DEFINITIONS ${NFSTBC_BOOTER_EXTRA_COMPILE_DEFINITIONS})
    set(CLR_EXTRA_COMPILE_DEFINITIONS ${NFSTBC_CLR_EXTRA_COMPILE_DEFINITIONS})

    #######################################
    # now the actual calls for building a target

    # add packages
    nf_add_common_packages()
    nf_add_platform_packages()

    #######################################

    add_subdirectory("common")

    if(NFSTBC_HAS_NANOBOOTER)
        add_subdirectory("nanoBooter")
    endif()

    add_subdirectory("nanoCLR")

    #######################
    # nanoBooter executable
    if(NFSTBC_HAS_NANOBOOTER)

        add_executable(
            # executables for project, project sources
            ${NANOBOOTER_PROJECT_NAME}.elf

            # extra build files 
            ${NFSTBC_BOOTER_EXTRA_SOURCE_FILES}
        )

        nf_add_platform_packages(TARGET ${NANOBOOTER_PROJECT_NAME})
        nf_add_platform_dependencies(${NANOBOOTER_PROJECT_NAME})

        nf_add_common_sources(TARGET ${NANOBOOTER_PROJECT_NAME})
        nf_add_platform_sources(${NANOBOOTER_PROJECT_NAME})

        # include directories for nanoBooter
        nf_add_common_include_directories(${NANOBOOTER_PROJECT_NAME})
        nf_add_platform_include_directories(${NANOBOOTER_PROJECT_NAME})

        # set compile options
        nf_set_compile_options(TARGET ${NANOBOOTER_PROJECT_NAME}.elf EXTRA_COMPILE_OPTIONS ${NFSTBC_BOOTER_EXTRA_COMPILE_OPTIONS})
        
        # set compile definitions
        nf_set_compile_definitions(TARGET ${NANOBOOTER_PROJECT_NAME}.elf BUILD_TARGET ${NANOBOOTER_PROJECT_NAME})

        # set linker files
        if(CMAKE_BUILD_TYPE MATCHES Debug OR CMAKE_BUILD_TYPE MATCHES RelWithDebInfo)
            nf_set_linker_file(${NANOBOOTER_PROJECT_NAME}.elf ${CMAKE_CURRENT_SOURCE_DIR}/nanoBooter/${NFSTBC_BOOTER_LINKER_FILE}-DEBUG.ld)
        else()
            nf_set_linker_file(${NANOBOOTER_PROJECT_NAME}.elf ${CMAKE_CURRENT_SOURCE_DIR}/nanoBooter/${NFSTBC_BOOTER_LINKER_FILE}.ld)
        endif()

        # set linker options
        nf_set_link_options(TARGET ${NANOBOOTER_PROJECT_NAME}.elf EXTRA_LINK_FLAGS ${NFSTBC_BOOTER_EXTRA_LINK_FLAGS})

        # set link maps
        ###########################################################
        # the sizes of CRT heap and ChibiOS stacks are defined here
        nf_set_link_map(
            TARGET 
                ${NANOBOOTER_PROJECT_NAME}.elf
            EXTRA_LINKMAP_PROPERTIES ${NFSTBC_BOOTER_EXTRA_LINKMAP_PROPERTIES})

        nf_clear_output_files_nanobooter()

    endif()

    #######################
    # nanoCLR executable
    add_executable(
        # executables for project, project sources
        ${NANOCLR_PROJECT_NAME}.elf

        # extra build files 
        ${NFSTBC_CLR_EXTRA_SOURCE_FILES}
    )

    nf_add_platform_packages(TARGET ${NANOCLR_PROJECT_NAME})
    nf_add_platform_dependencies(${NANOCLR_PROJECT_NAME})

    if(API_nanoFramework.System.Security.Cryptography)
        # need to add MbedTLS configuration file
        target_sources(NF_NativeAssemblies PRIVATE ${CMAKE_SOURCE_DIR}/src/PAL/COM/sockets/ssl/MbedTLS/nf_mbedtls_config.h)
    endif()

    nf_add_common_sources(TARGET ${NANOCLR_PROJECT_NAME} EXTRA_LIBRARIES ${CLR_EXTRA_LIBRARIES})
    nf_add_platform_sources(${NANOCLR_PROJECT_NAME})

    # include directories for nanoCLR
    nf_add_common_include_directories(${NANOCLR_PROJECT_NAME})
    nf_add_platform_include_directories(${NANOCLR_PROJECT_NAME})

    # set compile options
    nf_set_compile_options(TARGET ${NANOCLR_PROJECT_NAME}.elf EXTRA_COMPILE_OPTIONS ${NFSTBC_CLR_EXTRA_COMPILE_OPTIONS})

    if(USE_SECURITY_MBEDTLS_OPTION AND NOT RTOS_ESP32_CHECK)

        # MbedTLS requires setting a compiler definition in order to pass a config file
        target_compile_definitions(mbedtls PUBLIC -DMBEDTLS_CONFIG_FILE=\"${CMAKE_SOURCE_DIR}/src/PAL/COM/sockets/ssl/MbedTLS/nf_mbedtls_config.h\")
        target_compile_definitions(mbedcrypto PUBLIC -DMBEDTLS_CONFIG_FILE=\"${CMAKE_SOURCE_DIR}/src/PAL/COM/sockets/ssl/MbedTLS/nf_mbedtls_config.h\")
        target_compile_definitions(mbedx509 PUBLIC -DMBEDTLS_CONFIG_FILE=\"${CMAKE_SOURCE_DIR}/src/PAL/COM/sockets/ssl/MbedTLS/nf_mbedtls_config.h\")
        target_compile_definitions(p256m PUBLIC -DMBEDTLS_CONFIG_FILE=\"${CMAKE_SOURCE_DIR}/src/PAL/COM/sockets/ssl/MbedTLS/nf_mbedtls_config.h\")
        target_compile_definitions(everest PUBLIC -DMBEDTLS_CONFIG_FILE=\"${CMAKE_SOURCE_DIR}/src/PAL/COM/sockets/ssl/MbedTLS/nf_mbedtls_config.h\")

        # set include directories for MbedTLS
        set(MBEDTLS_INCLUDE_DIRECTORIES
            ${CMAKE_SOURCE_DIR}/src/CLR/Include
            ${CMAKE_SOURCE_DIR}/src/HAL/Include
            ${CMAKE_SOURCE_DIR}/src/PAL
            ${CMAKE_SOURCE_DIR}/src/PAL/Include
            ${CMAKE_SOURCE_DIR}/src/PAL/COM/sockets
            ${CMAKE_SOURCE_DIR}/src/PAL/COM/sockets/ssl/MbedTLS
            ${CMAKE_SOURCE_DIR}/src/DeviceInterfaces/Networking.Sntp
            ${CMAKE_SOURCE_DIR}/targets/${RTOS}/_include
            ${TARGET_BASE_LOCATION}/nanoCLR
            ${TARGET_BASE_LOCATION}
            ${CMAKE_BINARY_DIR}/targets/${RTOS}/${TARGET_BOARD}
            ${CMAKE_BINARY_DIR}/targets/${RTOS}/${TARGET_VENDOR}/${TARGET_BOARD}
        )

        # need to add extra include directories for MbedTLS
        target_include_directories(
            mbedtls PRIVATE
                ${MBEDTLS_INCLUDE_DIRECTORIES}
        )

        target_include_directories(
            mbedcrypto PRIVATE
                ${MBEDTLS_INCLUDE_DIRECTORIES}
        )

        target_include_directories(
            mbedx509 PRIVATE
                ${MBEDTLS_INCLUDE_DIRECTORIES}
        )

        target_include_directories(
            p256m PRIVATE
                ${MBEDTLS_INCLUDE_DIRECTORIES}
        )

        target_include_directories(
            everest PRIVATE
                ${MBEDTLS_INCLUDE_DIRECTORIES}
        )

        # platform implementation of hardware random provider
        target_sources(mbedcrypto PRIVATE ${BASE_PATH_FOR_CLASS_LIBRARIES_MODULES}/mbedtls_entropy_hardware_pool.c)

        nf_set_compile_options(TARGET mbedcrypto)
        nf_set_compile_options(TARGET mbedx509)
        nf_set_compile_options(TARGET mbedtls)
        nf_set_compile_definitions(TARGET mbedcrypto BUILD_TARGET ${NANOCLR_PROJECT_NAME})
        nf_set_compile_definitions(TARGET mbedx509 BUILD_TARGET ${NANOCLR_PROJECT_NAME})
        nf_set_compile_definitions(TARGET mbedtls BUILD_TARGET ${NANOCLR_PROJECT_NAME})

        # need to unset several flags for MbedTLS to compile correctly
        target_compile_options(mbedtls PRIVATE -Wno-undef -Wno-error=unused-function -Wno-error=discarded-qualifiers -Wno-error=unused-parameter)
        # Mbed TLS bignum ARM inline assembly can exceed available registers at -O0.
        target_compile_options(mbedcrypto PRIVATE $<$<CONFIG:Debug>:-Og> -Wno-undef -Wno-error=unused-function -Wno-error=discarded-qualifiers -Wno-error=unused-parameter)
        target_compile_options(mbedx509 PRIVATE -Wno-undef -Wno-error=unused-function -Wno-error=discarded-qualifiers -Wno-error=unused-parameter)

    endif()

    # set compile definitions
    nf_set_compile_definitions(TARGET ${NANOCLR_PROJECT_NAME}.elf BUILD_TARGET ${NANOCLR_PROJECT_NAME} )

    # set linker files
    if(CMAKE_BUILD_TYPE MATCHES Debug OR CMAKE_BUILD_TYPE MATCHES RelWithDebInfo)
        nf_set_linker_file(${NANOCLR_PROJECT_NAME}.elf ${CMAKE_CURRENT_SOURCE_DIR}/nanoCLR/${NFSTBC_CLR_LINKER_FILE}-DEBUG.ld)
    else()
        nf_set_linker_file(${NANOCLR_PROJECT_NAME}.elf ${CMAKE_CURRENT_SOURCE_DIR}/nanoCLR/${NFSTBC_CLR_LINKER_FILE}.ld)
    endif()

    # set linker options
    nf_set_link_options(TARGET ${NANOCLR_PROJECT_NAME}.elf EXTRA_LINK_FLAGS ${NFSTBC_CLR_EXTRA_LINK_FLAGS})

    # set link maps
    ###########################################################
    # the sizes of CRT heap and ChibiOS stacks are defined here
    nf_set_link_map(
        TARGET 
            ${NANOCLR_PROJECT_NAME}.elf
        EXTRA_LINKMAP_PROPERTIES ${NFSTBC_CLR_EXTRA_LINKMAP_PROPERTIES})

    # generate output files
    if(NFSTBC_HAS_NANOBOOTER)
        nf_generate_build_output_files(${NANOBOOTER_PROJECT_NAME}.elf)
    endif()

    nf_generate_build_output_files(${NANOCLR_PROJECT_NAME}.elf)

    # MCUboot validates nanoCLR, so it has to be signed (there's no nanoBooter with MCUboot, see check above)
    if(NF_FEATURE_HAS_MCUBOOT)
        nf_sign_nanoclr_image()
    endif()

    nf_clear_output_files_nanoclr()

endmacro()

# macro to clear binary files related with nanoBooter from output
# to make sure that the build file it's up to date
macro(nf_clear_common_output_files_nanobooter)
    list(APPEND BOOTER_BUILD_FILES_TO_REMOVE ${CMAKE_BINARY_DIR}/${NANOBOOTER_PROJECT_NAME}.bin)
    list(APPEND BOOTER_BUILD_FILES_TO_REMOVE ${CMAKE_BINARY_DIR}/${NANOBOOTER_PROJECT_NAME}.elf)
    list(APPEND BOOTER_BUILD_FILES_TO_REMOVE ${CMAKE_BINARY_DIR}/${NANOBOOTER_PROJECT_NAME}.hex)

    add_custom_command(
        TARGET ${NANOBOOTER_PROJECT_NAME}.elf
        PRE_BUILD
        COMMAND ${CMAKE_COMMAND} -E remove -f ${BOOTER_BUILD_FILES_TO_REMOVE}
        COMMAND_EXPAND_LISTS
        COMMENT "Removing nanoBooter bin and elf files from build folder"
    )
    
endmacro()

# macro to clear binary files related with nanoCLR from output
# to make sure that the build file it's up to date
macro(nf_clear_common_output_files_nanoclr)
    list(APPEND CLR_BUILD_FILES_TO_REMOVE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.bin)
    list(APPEND CLR_BUILD_FILES_TO_REMOVE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.signed.bin)
    list(APPEND CLR_BUILD_FILES_TO_REMOVE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.signed.hex)
    list(APPEND CLR_BUILD_FILES_TO_REMOVE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.elf)
    list(APPEND CLR_BUILD_FILES_TO_REMOVE ${CMAKE_BINARY_DIR}/${NANOCLR_PROJECT_NAME}.hex)

    add_custom_command(
        TARGET ${NANOCLR_PROJECT_NAME}.elf
        PRE_BUILD
        COMMAND ${CMAKE_COMMAND} -E remove -f ${CLR_BUILD_FILES_TO_REMOVE}
        COMMAND_EXPAND_LISTS
        COMMENT "Removing nanoCLR bin and elf files from build folder"
    )

endmacro()

# function to check the path limit in Windows
function(nf_check_path_limits)

    # only need to check in Windows
    if (WIN32)
        set(FILESYSTEM_REG_PATH "HKLM\\SYSTEM\\CurrentControlSet\\Control\\FileSystem")
        
        cmake_host_system_information(RESULT WIN_LONG_PATH_OPTION QUERY WINDOWS_REGISTRY ${FILESYSTEM_REG_PATH} VALUE LongPathsEnabled)
        if(${WIN_LONG_PATH_OPTION} EQUAL 0)
            message(STATUS "******* WARNING ******\n\nWindows path limit is too short.\nPlease enable long paths in Windows registry.\nSee https://docs.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation?tabs=cmd#enable-long-paths-in-windows-10-version-1607-and-later\n\n")
        
            # try setting limits to overcome this 
            set(CMAKE_OBJECT_PATH_MAX 260)
            set(CMAKE_OBJECT_NAME_MAX 255)
        endif()

    endif()

endfunction()

function(nf_add_mbedtls_library)

    # check if MBEDTLS_SOURCE was specified or if it's empty (default is empty)
    set(NO_MBEDTLS_SOURCE TRUE)

    if(MBEDTLS_SOURCE)
        if(NOT ${MBEDTLS_SOURCE} STREQUAL "")
            set(NO_MBEDTLS_SOURCE FALSE)
        endif()
    endif()

    # set tag for currently supported version
    # WHEN CHANGING THIS MAKE SURE TO UPDATE THE DEV CONTAINERS
    set(MBEDTLS_GIT_TAG "mbedtls-3.6.7")

    # set options for Mbed TLS
    option(ENABLE_TESTING "no testing when building Mbed TLS." OFF)

    if(NO_MBEDTLS_SOURCE)
        # no Mbed TLS source specified, download it from it's repo
        message(STATUS "Mbed TLS ${MBEDTLS_GIT_TAG} from GitHub repo")

        FetchContent_Declare(
            mbedtls
            GIT_REPOSITORY https://github.com/ARMmbed/mbedtls
            GIT_TAG ${MBEDTLS_GIT_TAG}
            UPDATE_DISCONNECTED ON
        )

    else()
        # MbedTLS source was specified

        message(STATUS "Mbed TLS ${MBEDTLS_GIT_TAG} (source from: ${MBEDTLS_SOURCE})")
            
        FetchContent_Declare(
            mbedtls
            SOURCE_DIR ${MBEDTLS_SOURCE}
        )

    endif()

    # don't include tests or programs, only build libraries
    set(ENABLE_TESTING CACHE BOOL OFF)
    set(ENABLE_PROGRAMS CACHE BOOL OFF)

    cmake_policy(SET CMP0048 NEW)

    set(MBEDTLS_AS_SUBPROJECT TRUE)
    set(DISABLE_PACKAGE_CONFIG_AND_INSTALL OFF)

    # Fetch and add the MbedTLS library
    FetchContent_MakeAvailable(mbedtls)

endfunction()

# PLATFORM_INCLUDES with platform and target include paths to be added to lwIP
function(nf_add_lwip_library)

    # parse arguments
    cmake_parse_arguments(NFLWIP "" "" "PLATFORM_INCLUDES" ${ARGN})

    message(STATUS "NFLWIP_PLATFORM_INCLUDES ${NFLWIP_PLATFORM_INCLUDES}")
    
    # check if LWIP_SOURCE was specified or if it's empty (default is empty)
    set(NO_LWIP_SOURCE TRUE)

    if(LWIP_SOURCE)
        if(NOT ${LWIP_SOURCE} STREQUAL "")
            set(NO_LWIP_SOURCE FALSE)
        endif()
    endif()

    # set tag for currently supported version
    # WHEN CHANGING THIS MAKE SURE TO UPDATE THE DEV CONTAINERS
    set(LWIP_GIT_TAG "STABLE-2_1_3_RELEASE")

    if(NO_LWIP_SOURCE)
        # no lwIP source specified, download it from it's repo
        message(STATUS "LWIP ${LWIP_GIT_TAG} from Git repo")

        FetchContent_Declare(
            lwIP
            GIT_REPOSITORY https://github.com/lwip-tcpip/lwip.git
            GIT_TAG ${LWIP_GIT_TAG}
            UPDATE_DISCONNECTED ON
        )

    else()
        # lwIP source was specified

        message(STATUS "LWIP ${LWIP_GIT_TAG} (source from: ${LWIP_SOURCE})")
            
        FetchContent_Declare(
            lwIP
            SOURCE_DIR ${LWIP_SOURCE}
        )

    endif()

    # Check if population has already been performed
    FetchContent_GetProperties(lwip)

    if(NOT lwIP_POPULATED)
        # Fetch the content using previously declared details
        FetchContent_MakeAvailable(lwIP)
    endif()

    ########################################################################
    # add lwipdocs target, just to keep cmake happy when Doxygen is not found
    # (newer lwIP versions create this target themselves when Doxygen is present)
    if(NOT TARGET lwipdocs)
        add_custom_target(lwipdocs)
    endif()
    ########################################################################

endfunction()

# CYW43 driver for WiFi targets (Pico W, etc.)
function(nf_add_cyw43_driver_library)

    # check if CYW43_DRIVER_SOURCE was specified or if it's empty (default is empty)
    set(NO_CYW43_SOURCE TRUE)

    if(CYW43_DRIVER_SOURCE)
        if(NOT ${CYW43_DRIVER_SOURCE} STREQUAL "")
            set(NO_CYW43_SOURCE FALSE)
        endif()
    endif()

    # set tag for currently supported version
    set(CYW43_DRIVER_GIT_TAG "main")

    if(NO_CYW43_SOURCE)
        # no CYW43 source specified, download it from its repo
        message(STATUS "CYW43 driver from GitHub repo")

        FetchContent_Declare(
            cyw43_driver
            GIT_REPOSITORY https://github.com/georgerobotics/cyw43-driver.git
            GIT_TAG ${CYW43_DRIVER_GIT_TAG}
            GIT_SHALLOW TRUE
            GIT_CONFIG "core.fileMode=false"
            UPDATE_DISCONNECTED ON
        )

    else()
        # CYW43 source was specified
        message(STATUS "CYW43 driver (source from: ${CYW43_DRIVER_SOURCE})")

        FetchContent_Declare(
            cyw43_driver
            SOURCE_DIR ${CYW43_DRIVER_SOURCE}
        )

    endif()

    # Check if population has already been performed
    FetchContent_GetProperties(cyw43_driver)

    if(NOT cyw43_driver_POPULATED)
        FetchContent_MakeAvailable(cyw43_driver)
    endif()

endfunction()
