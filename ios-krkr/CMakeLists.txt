# SPDX-License-Identifier: GPL-3.0-or-later
if(NOT IOS)
    message(FATAL_ERROR "This target requires an iPhoneOS SDK")
endif()
foreach(t engine_api aether_krkr2_runtime)
    set_target_properties(${t} PROPERTIES C_VISIBILITY_PRESET default CXX_VISIBILITY_PRESET default)
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/core.cpp" "#include <engine_api.h>\nstatic_assert(ENGINE_API_VERSION == 0x01060000u);\n")
add_library(AetherCore SHARED "${CMAKE_CURRENT_BINARY_DIR}/core.cpp")
set_target_properties(AetherCore PROPERTIES FRAMEWORK ON MACOSX_FRAMEWORK_IDENTIFIER org.kirikiri.ios.AetherCore
    MACOSX_FRAMEWORK_SHORT_VERSION_STRING 1.0 MACOSX_FRAMEWORK_BUNDLE_VERSION 1
    BUILD_WITH_INSTALL_NAME_DIR ON INSTALL_NAME_DIR "@rpath" XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO)
target_compile_features(AetherCore PRIVATE cxx_std_17)
# Motion and drawing plugins also reference this archive normally. Preserve
# all static registrations when the final iOS shared library is linked.
set_property(TARGET AetherCore PROPERTY LINK_LIBRARY_OVERRIDE_krkr2plugin WHOLE_ARCHIVE)
set(iconv_archive "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib/libiconv.a")
if(EXISTS "${iconv_archive}")
    target_link_libraries(AetherCore PRIVATE "${iconv_archive}")
endif()
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/exports.txt" exports)
foreach(sym IN LISTS exports)
    target_link_options(AetherCore PRIVATE "LINKER:-u,${sym}")
endforeach()
target_link_options(AetherCore PRIVATE "LINKER:-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/exports.txt" "LINKER:-ObjC")
target_link_libraries(AetherCore PRIVATE aether_krkr2_runtime engine_api iconv z bz2 xml2 resolv)
foreach(lib UIKit Foundation CoreFoundation AVFAudio AVFoundation AudioToolbox CoreAudio CoreMedia CoreVideo CoreGraphics CoreText QuartzCore Accelerate VideoToolbox ImageIO Metal Security GameController CoreMotion SystemConfiguration OpenGLES UniformTypeIdentifiers MobileCoreServices CoreHaptics Photos CoreBluetooth AVKit MetalKit WebKit PhotosUI StoreKit)
    target_link_options(AetherCore PRIVATE "SHELL:-framework ${lib}")
endforeach()
