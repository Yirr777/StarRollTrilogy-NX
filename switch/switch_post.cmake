# Nintendo Switch: included by CMakeLists.txt after the game's targets. NX_TARGET (the program's target), NX_APP_ID (its
# folder on the SD card and the .nro's name) and NX_APP_NAME can be set before, for another game's project (MP2, MP3,
# Trinity); they default to Star Roll 3's (Mario Party 3). Links the game with NVK (Mesa's Vulkan driver,
# static: Horizon has no dynamic loader), libnx and devkitPro's portlibs, adds the Switch layer (switch/src/) and makes
# the .nro.
if (NOT NX_TARGET)
    set(NX_TARGET MarioParty3Recompiled)
endif()
if (NOT NX_APP_ID)
    set(NX_APP_ID starroll3)
endif()
if (NOT NX_APP_NAME)
    set(NX_APP_NAME "Star Roll 3")
endif()
if (NOT NX_APP_VERSION)
    set(NX_APP_VERSION "0.1.0") # Star Roll 3's own, the releases' tags (the upstream recomp's is in main.cpp)
endif()
# The GitHub repository whose releases the update check asks for (nx_update.cpp); empty turns the check off.
if (NOT DEFINED NX_UPDATE_REPO)
    set(NX_UPDATE_REPO "Yirr777/StarRoll3-NX")
endif()
if (NOT MP_NVK_LIB OR NOT EXISTS "${MP_NVK_LIB}")
    message(FATAL_ERROR "MP_NVK_LIB: NVK's libvulkan.a with its vk* symbols renamed (switch/build.sh makes it)")
endif()

set(NX_LAYER_DIR "${CMAKE_CURRENT_LIST_DIR}")
target_sources(${NX_TARGET} PRIVATE
    ${NX_LAYER_DIR}/src/nx_platform.cpp
    ${NX_LAYER_DIR}/src/nx_input.cpp
    ${NX_LAYER_DIR}/src/nx_options.cpp
    ${NX_LAYER_DIR}/src/nx_textures.cpp
    ${NX_LAYER_DIR}/src/nx_language.cpp
    ${NX_LAYER_DIR}/src/nx_update.cpp
    ${NX_LAYER_DIR}/src/nx_fps.cpp
    ${NX_LAYER_DIR}/src/nx_glyphs.cpp
    ${NX_LAYER_DIR}/src/nx_images.cpp
)
set_source_files_properties(${NX_LAYER_DIR}/src/nx_platform.cpp ${NX_LAYER_DIR}/src/nx_textures.cpp ${NX_LAYER_DIR}/src/nx_language.cpp
    ${NX_LAYER_DIR}/src/nx_update.cpp PROPERTIES
    COMPILE_DEFINITIONS "NX_APP_ID=\"${NX_APP_ID}\";NX_APP_NAME=\"${NX_APP_NAME}\";NX_APP_VERSION=\"${NX_APP_VERSION}\";NX_UPDATE_REPO=\"${NX_UPDATE_REPO}\"")
target_link_libraries(${NX_TARGET} PRIVATE
    "${MP_NVK_LIB}"
    "${DEVKITPRO}/portlibs/switch/lib/libdrm_nouveau.a"
    SDL2 freetype harfbuzz freetype png bz2 z EGL glapi drm_nouveau nx m)
target_link_options(${NX_TARGET} PRIVATE
    "-Wl,--undefined=vk_icdGetInstanceProcAddr"
    "-Wl,--wrap=pthread_create,--wrap=pthread_detach,--wrap=pthread_join"
    # devkitPro's SDL opens the system's controller screen, for eight players, whenever the Joy-Con leave the console:
    # nx_input.cpp opens its own, for the game's four, instead.
    "-Wl,--wrap=hidLaShowControllerSupportForSystem")

nx_generate_nacp(${NX_TARGET}.nacp
    NAME "${NX_APP_NAME}"
    AUTHOR "Yirr777, from n64hub's recomp"
    VERSION "${NX_APP_VERSION}")
nx_create_nro(${NX_TARGET}
    OUTPUT "${NX_APP_ID}.nro"
    NACP ${NX_TARGET}.nacp
    ICON "${NX_LAYER_DIR}/icon.jpg")

# The patches' functions take the place of the originals: RecompiledFuncs' are weak on Switch (N64Recomp's recomp.h),
# these strong, since GCC has no equivalent of clang's weak inline definitions.
target_compile_definitions(PatchesLib PRIVATE RECOMP_FUNC_STRONG)
