cmake_minimum_required(VERSION 3.22)

project(SoftComputingTracker VERSION 1.0.0)

# Location of the Tracktion Engine checkout (contains modules/juce as well)
set(TRACKTION_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../tracktion_engine"
    CACHE PATH "Path to the tracktion_engine repository")
get_filename_component(TRACKTION_ENGINE_DIR "${TRACKTION_ENGINE_DIR}" ABSOLUTE)

if (NOT EXISTS "${TRACKTION_ENGINE_DIR}/modules/tracktion_engine")
    message(FATAL_ERROR "tracktion_engine not found at ${TRACKTION_ENGINE_DIR} - set -DTRACKTION_ENGINE_DIR=...")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    # Static C/C++ runtime: the exe runs on any Windows without the VC++ redistributable
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if (APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "" FORCE)
endif()

add_subdirectory("${TRACKTION_ENGINE_DIR}/modules/juce" ./juce)
add_subdirectory("${TRACKTION_ENGINE_DIR}/modules" ./tracktion)

juce_add_gui_app(SoftComputingTracker
    PRODUCT_NAME "Soft Computing Tracker"
    COMPANY_NAME "SoftComputing"
    BUNDLE_ID "com.softcomputing.softcomputingtracker"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/AppIcon.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    DOCUMENT_EXTENSIONS ltproj
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE)

juce_generate_juce_header(SoftComputingTracker)

# Images compiled into the app (BinaryData::...): the Soft Computing logo, downscaled from
# assets/SoftComputing-logo.png (AppIcon.png = the same logo on the macOS icon tile)
juce_add_binary_data(SoftComputingTrackerData SOURCES assets/SoftComputing-logo-640.png)

set(LT_APP_SOURCES
    Source/Main.cpp
    Source/TrackerEngine.cpp
    Source/TrackerSequencerPlugin.cpp
    Source/SlicerSamplerPlugin.cpp
    Source/SliceEditor.cpp
    Source/MixerView.cpp
    Source/PatternEditor.cpp
    Source/MainComponent.cpp
    Source/PluginWindow.cpp
    Source/ProjectFile.cpp)

target_sources(SoftComputingTracker PRIVATE ${LT_APP_SOURCES})

# JUCE's recommended warnings (-Wconversion, -Wsign-conversion, -Wshadow-all, ...) on the app's own
# sources only: linking juce::juce_recommended_warning_flags would also apply them to the JUCE and
# Tracktion module sources compiled into this target.
get_target_property(LT_WARNING_FLAGS juce::juce_recommended_warning_flags INTERFACE_COMPILE_OPTIONS)
set_source_files_properties(${LT_APP_SOURCES} PROPERTIES COMPILE_OPTIONS "${LT_WARNING_FLAGS}")

target_include_directories(SoftComputingTracker PRIVATE Source)

target_compile_definitions(SoftComputingTracker PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0)

target_link_libraries(SoftComputingTracker PRIVATE
    SoftComputingTrackerData
    tracktion::tracktion_core
    tracktion::tracktion_engine
    tracktion::tracktion_graph
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)

if (APPLE)
    target_compile_options(SoftComputingTracker PRIVATE "-fno-aligned-allocation")
    target_compile_definitions(SoftComputingTracker PRIVATE JUCE_PLUGINHOST_AU=1)   # Audio Units are macOS-only
endif()

if (MSVC)
    # /bigobj: Tracktion's and the app's big translation units; /utf-8: sources are UTF-8
    target_compile_options(SoftComputingTracker PRIVATE /bigobj /utf-8 /MP)
endif()

# Where the app's data folders (Cmajor patches / views, licenses) go: Contents/Resources inside the
# macOS bundle, a Resources folder next to the exe elsewhere. CmajorSupport.cpp reads the same places.
if (APPLE)
    set(LT_RESOURCES_DIR "$<TARGET_BUNDLE_CONTENT_DIR:SoftComputingTracker>/Resources")
else()
    set(LT_RESOURCES_DIR "$<TARGET_FILE_DIR:SoftComputingTracker>/Resources")
endif()

# lt_sync_folder(<target> <comment> <source dir> <dest dir> [exclude globs...]): a target that runs on
# every build (after the app), so editing a file re-syncs it without relinking, and a file removed
# from the source is removed from the copy.
function(lt_sync_folder target comment src dest)
    if (APPLE)
        set(excludes --exclude .DS_Store)
        foreach (e IN LISTS ARGN)
            list(APPEND excludes --exclude "${e}")
        endforeach()
        add_custom_target(${target} ALL
            COMMAND ${CMAKE_COMMAND} -E make_directory "${dest}"
            COMMAND rsync -a --delete ${excludes} "${src}/" "${dest}/"
            COMMENT "${comment}" VERBATIM)
    else()
        add_custom_target(${target} ALL
            COMMAND ${CMAKE_COMMAND} -E remove_directory "${dest}"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${src}" "${dest}"
            COMMENT "${comment}" VERBATIM)
    endif()
    add_dependencies(${target} SoftComputingTracker)
endfunction()

#==============================================================================
# Cmajor patch hosting (Tracktion's TRACKTION_ENABLE_CMAJOR format). Needs the Cmajor
# headers at build time; the JIT runtime (libCmajPerformer.dylib / CmajPerformer.dll) is loaded at
# startup, either from the app itself (copied in below) or from a Cmajor install - see CmajorSupport.h
set(CMAJOR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../cmajor-main"
    CACHE PATH "Path to the Cmajor repository (for its include/ folder)")
get_filename_component(CMAJOR_DIR "${CMAJOR_DIR}" ABSOLUTE)
option(LT_ENABLE_CMAJOR "Host Cmajor patches" ON)
set(CMAJOR_PERFORMER_DYLIB "$ENV{HOME}/Library/Audio/Plug-Ins/VST3/libCmajPerformer.dylib"
    CACHE FILEPATH "libCmajPerformer.dylib / CmajPerformer.dll to bundle into the app (empty = don't bundle)")
file(TO_CMAKE_PATH "${CMAJOR_PERFORMER_DYLIB}" CMAJOR_PERFORMER_DYLIB)

target_sources(SoftComputingTracker PRIVATE Source/CmajorSupport.cpp)

if (LT_ENABLE_CMAJOR AND EXISTS "${CMAJOR_DIR}/include/cmajor/helpers/cmaj_JUCEPluginFormat.h")
    # Cmajor's headers include "../../choc/..." next to include/cmajor. A source snapshot may lack
    # that submodule, and Tracktion picks up <choc/...> from the include path too, so both are
    # pointed at one choc: Cmajor's own if present, else Tracktion's bundled copy.
    if (EXISTS "${CMAJOR_DIR}/include/choc/platform/choc_Platform.h")
        set(CMAJOR_CHOC_DIR "${CMAJOR_DIR}/include/choc")
    else()
        set(CMAJOR_CHOC_DIR "${TRACKTION_ENGINE_DIR}/modules/3rd_party/choc/choc")
    endif()

    # (clang resolves quoted includes from a header's real path, so the cmajor headers are
    #  copied - not symlinked - next to a choc link; they're ~700 KB)
    set(CMAJOR_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/cmajor_include")
    file(REMOVE_RECURSE "${CMAJOR_INCLUDE_DIR}")
    file(MAKE_DIRECTORY "${CMAJOR_INCLUDE_DIR}")
    file(COPY "${CMAJOR_DIR}/include/cmajor" DESTINATION "${CMAJOR_INCLUDE_DIR}")
    if (WIN32)
        file(COPY "${CMAJOR_CHOC_DIR}" DESTINATION "${CMAJOR_INCLUDE_DIR}")   # no symlinks without privileges
        get_filename_component(_choc_name "${CMAJOR_CHOC_DIR}" NAME)
        if (NOT _choc_name STREQUAL "choc")
            file(RENAME "${CMAJOR_INCLUDE_DIR}/${_choc_name}" "${CMAJOR_INCLUDE_DIR}/choc")
        endif()
    else()
        file(CREATE_LINK "${CMAJOR_CHOC_DIR}" "${CMAJOR_INCLUDE_DIR}/choc" SYMBOLIC)
    endif()

    # Patch the copy: Cmajor's JUCE wrapper only looks for the runtime in fixed places
    # (Contents/Resources, next to the executable). Make it reuse the one CmajorSupport.cpp
    # already loaded (bundled in Contents/Frameworks or a Cmajor install).
    set(CMAJ_PLUGIN_H "${CMAJOR_INCLUDE_DIR}/cmajor/helpers/cmaj_JUCEPlugin.h")
    file(READ "${CMAJ_PLUGIN_H}" CMAJ_PLUGIN_SRC)
    set(CMAJ_DLL_HOOK "            if (initialised)\n                return true;\n")
    string(FIND "${CMAJ_PLUGIN_SRC}" "${CMAJ_DLL_HOOK}" CMAJ_DLL_HOOK_POS)
    if (CMAJ_DLL_HOOK_POS EQUAL -1)
        message(FATAL_ERROR "Can't patch ${CMAJ_PLUGIN_H}: initialiseDLL() changed - update CMakeLists.txt")
    endif()
    string(REPLACE "${CMAJ_DLL_HOOK}"
        "${CMAJ_DLL_HOOK}\n            if (cmaj::Library::getSharedLibraryPtr() != nullptr)   // Soft Computing Tracker: already loaded\n                return initialised = true;\n"
        CMAJ_PLUGIN_SRC "${CMAJ_PLUGIN_SRC}")

    # Patch the copy: a parameter's number of steps also comes from its "step" annotation (Cmajor only
    # reports it for "discrete" ones, which Faust exports never are), so a mapped CC can split 00-7F
    # into one zone per value (CcMap). Only when the range is a whole number of steps.
    set(CMAJ_STEPS_HOOK "            return AudioProcessor::getDefaultNumParameterSteps();\n")
    string(FIND "${CMAJ_PLUGIN_SRC}" "${CMAJ_STEPS_HOOK}" CMAJ_STEPS_HOOK_POS)
    if (CMAJ_STEPS_HOOK_POS EQUAL -1)
        message(FATAL_ERROR "Can't patch ${CMAJ_PLUGIN_H}: getNumSteps() changed - update CMakeLists.txt")
    endif()
    string(REPLACE "${CMAJ_STEPS_HOOK}"
        "            if (patchParam != nullptr && patchParam->properties.step > 0)   // [SoftComputingTracker patch]\n            {\n                const auto steps = (patchParam->properties.maxValue - patchParam->properties.minValue) / patchParam->properties.step;\n\n                if (steps >= 0.99f && steps < 1.0e6f && std::abs (steps - std::round (steps)) < 0.01f)\n                    return static_cast<int> (std::round (steps)) + 1;\n            }\n\n${CMAJ_STEPS_HOOK}"
        CMAJ_PLUGIN_SRC "${CMAJ_PLUGIN_SRC}")
    file(WRITE "${CMAJ_PLUGIN_H}" "${CMAJ_PLUGIN_SRC}")

    # Patch the copy: let the app replace Cmajor's built-in web assets (cmaj_api/...), so patches
    # without a GUI of their own get Soft Computing Tracker's generic view (cmajorViews/) instead of
    # Cmajor's. A patch's own files still come first. The hook is set in CmajorSupport.cpp.
    set(CMAJ_HELPERS_H "${CMAJOR_INCLUDE_DIR}/cmajor/helpers/cmaj_PatchHelpers.h")
    file(READ "${CMAJ_HELPERS_H}" CMAJ_HELPERS_SRC)
    set(CMAJ_RES_FN "inline std::optional<std::string> readJavascriptResource (std::string_view path, const PatchManifest* manifest)\n{\n")
    set(CMAJ_RES_HOOK "    if (choc::text::startsWith (pathToFind, \"cmaj_api/\"))\n    {\n")
    string(FIND "${CMAJ_HELPERS_SRC}" "${CMAJ_RES_FN}" CMAJ_RES_FN_POS)
    string(FIND "${CMAJ_HELPERS_SRC}" "${CMAJ_RES_HOOK}" CMAJ_RES_HOOK_POS)
    if (CMAJ_RES_FN_POS EQUAL -1 OR CMAJ_RES_HOOK_POS EQUAL -1)
        message(FATAL_ERROR "Can't patch ${CMAJ_HELPERS_H}: readJavascriptResource() changed - update CMakeLists.txt")
    endif()
    string(REPLACE "${CMAJ_RES_FN}"
        "/// [SoftComputingTracker patch] Host override for cmaj_api/ resources: return a file's content, or nothing to use Cmajor's own.\ninline std::function<std::optional<std::string> (const std::string&)> softComputingTrackerResourceOverride;\n\n${CMAJ_RES_FN}"
        CMAJ_HELPERS_SRC "${CMAJ_HELPERS_SRC}")
    string(REPLACE "${CMAJ_RES_HOOK}"
        "    if (softComputingTrackerResourceOverride && choc::text::startsWith (pathToFind, \"cmaj_api/\"))   // [SoftComputingTracker patch]\n        if (auto content = softComputingTrackerResourceOverride (pathToFind))\n            return content;\n\n${CMAJ_RES_HOOK}"
        CMAJ_HELPERS_SRC "${CMAJ_HELPERS_SRC}")
    file(WRITE "${CMAJ_HELPERS_H}" "${CMAJ_HELPERS_SRC}")

    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAJOR_DIR}/include/cmajor")

    message(STATUS "Cmajor support ON (headers: ${CMAJOR_DIR}/include, choc: ${CMAJOR_CHOC_DIR})")
    target_include_directories(SoftComputingTracker PRIVATE "${CMAJOR_INCLUDE_DIR}")
    target_compile_definitions(SoftComputingTracker PRIVATE TRACKTION_ENABLE_CMAJOR=1 CMAJOR_DLL=1)

    if (APPLE)
        target_link_libraries(SoftComputingTracker PRIVATE "-framework WebKit")   # patch GUIs (choc::ui::WebView)

        if (CMAJOR_PERFORMER_DYLIB AND EXISTS "${CMAJOR_PERFORMER_DYLIB}")
            message(STATUS "Bundling Cmajor runtime: ${CMAJOR_PERFORMER_DYLIB}")
            # Copied with its own (Cmajor Software Developer ID) signature intact
            add_custom_command(TARGET SoftComputingTracker POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:SoftComputingTracker>/Frameworks"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAJOR_PERFORMER_DYLIB}"
                        "$<TARGET_BUNDLE_CONTENT_DIR:SoftComputingTracker>/Frameworks/libCmajPerformer.dylib"
                VERBATIM)
        else()
            message(STATUS "Cmajor runtime not bundled (set CMAJOR_PERFORMER_DYLIB) - an installed one is used if found")
        endif()
    elseif (WIN32)
        if (CMAJOR_PERFORMER_DYLIB AND EXISTS "${CMAJOR_PERFORMER_DYLIB}")
            message(STATUS "Bundling Cmajor runtime: ${CMAJOR_PERFORMER_DYLIB}")

            # The app links the VC++ runtime statically but CmajPerformer.dll needs the DLLs, which not
            # every PC has: they go next to the exe too
            set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
            include(InstallRequiredSystemLibraries)
            set(LT_VC_RUNTIME ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS})
            list(FILTER LT_VC_RUNTIME INCLUDE REGEX "[/\\\\](msvcp140|vcruntime140|vcruntime140_1)\\.dll$")
            list(LENGTH LT_VC_RUNTIME LT_VC_RUNTIME_COUNT)

            if (NOT LT_VC_RUNTIME_COUNT EQUAL 3)
                message(FATAL_ERROR "VC++ runtime DLLs for CmajPerformer.dll not found (got: ${LT_VC_RUNTIME})")
            endif()

            add_custom_command(TARGET SoftComputingTracker POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAJOR_PERFORMER_DYLIB}" ${LT_VC_RUNTIME}
                        "$<TARGET_FILE_DIR:SoftComputingTracker>"
                VERBATIM)
        else()
            message(WARNING "Cmajor runtime not bundled (set CMAJOR_PERFORMER_DYLIB to CmajPerformer.dll): Cmajor patches only work where Cmajor is installed")
        endif()
    endif()

    # Bundled patches: every patch folder in cmajorPatches/ ships in Resources/CmajorPatches (on macOS
    # plain data sealed by the app's signature) and is scanned at startup - see CmajorSupport.h.
    set(LT_CMAJOR_PATCHES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmajorPatches")
    if (EXISTS "${LT_CMAJOR_PATCHES_DIR}")
        message(STATUS "Bundling Cmajor patches from ${LT_CMAJOR_PATCHES_DIR}")
        lt_sync_folder(SoftComputingTrackerCmajorPatches "Syncing bundled Cmajor patches"
                       "${LT_CMAJOR_PATCHES_DIR}" "${LT_RESOURCES_DIR}/CmajorPatches")
    endif()

    # The app's own patch views (generic-patch-view.js replaces Cmajor's generic view) ->
    # Resources/CmajorViews, re-synced every build like the patches
    set(LT_CMAJOR_VIEWS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmajorViews")
    if (EXISTS "${LT_CMAJOR_VIEWS_DIR}")
        lt_sync_folder(SoftComputingTrackerCmajorViews "Syncing Cmajor patch views"
                       "${LT_CMAJOR_VIEWS_DIR}" "${LT_RESOURCES_DIR}/CmajorViews" "*.md" preview.html)
    endif()
else()
    message(STATUS "Cmajor support OFF")
endif()

# License texts (GPLv3 + third-party notices) -> Resources/Licenses, every build.
# The Help window's LICENSE tab points here.
add_custom_target(SoftComputingTrackerLicenses ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${LT_RESOURCES_DIR}/Licenses"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
            "${CMAKE_CURRENT_SOURCE_DIR}/LICENSING.md"
            "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
            "${LT_RESOURCES_DIR}/Licenses/"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/licenses" "${LT_RESOURCES_DIR}/Licenses/licenses"
    COMMENT "Copying license files"
    VERBATIM)
add_dependencies(SoftComputingTrackerLicenses SoftComputingTracker)
