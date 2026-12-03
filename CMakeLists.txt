# To get started on a new plugin, copy this entire folder (containing this file and C++ sources) to
# a convenient location, and then start making modifications.

# The first line of any CMake project should be a call to `cmake_minimum_required`, which checks
# that the installed CMake will be able to understand the following CMakeLists, and ensures that
# CMake's behaviour is compatible with the named version. This is a standard CMake command, so more
# information can be found in the CMake docs.

cmake_minimum_required(VERSION 3.15)


if (WIN32)
    #set (CMAKE_GENERATOR_TOOLSET ClangCL)
    #static linking in Windows
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    if (MSVC)
        # SonobusTW: the source files are UTF-8 (e.g. the "≈" and "·" in the Who's here list),
        # and the editor file is very large
        add_compile_options(/utf-8 /bigobj)
    endif()
endif()

# If we are compiling for Mac OS we want to target OS versions down to 10.9
option(UniversalBinary "Build universal binary for mac" ON)

if (APPLE)
    set (CMAKE_OSX_DEPLOYMENT_TARGET "10.10" CACHE INTERNAL "")
    if (UniversalBinary)
        set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE INTERNAL "")
        #set(CMAKE_OSX_ARCHITECTURES arm64 x86_64)        
    endif()
endif()







# The top-level CMakeLists.txt file for a project must contain a literal, direct call to the
# `project()` command. `project()` sets up some helpful variables that describe source/binary
# directories, and the current project version. This is a standard CMake command.

project(SonoBus VERSION 1.7.2)

set(BUILDVERSION 80)

# ---- SonobusTW build number ----
# Build number = number of SonobusTW commits on top of the official SonoBus 1.7.2
# release (commit 35f1062d), so it goes up by one with every committed change.
set(TW_BASE_COMMIT 35f1062d)
set(TW_ASIO 1)   # turned off below on Windows if the ASIO SDK isn't there
execute_process(COMMAND git rev-list --count ${TW_BASE_COMMIT}..HEAD
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                OUTPUT_VARIABLE TW_BUILD_NUMBER OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND git rev-parse --short=8 HEAD
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                OUTPUT_VARIABLE TW_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND git status --porcelain --untracked-files=no
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                OUTPUT_VARIABLE TW_DIRTY OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
# no Git (e.g. a copy on a Windows PC): use tw-version.txt ("<build number> <commit>"),
# which the packaging script writes next to this file
if (NOT TW_BUILD_NUMBER AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tw-version.txt)
    file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/tw-version.txt TW_VERSION_FILE LIMIT_COUNT 1)
    string(REPLACE " " ";" TW_VERSION_PARTS "${TW_VERSION_FILE}")
    list(GET TW_VERSION_PARTS 0 TW_BUILD_NUMBER)
    list(LENGTH TW_VERSION_PARTS TW_VERSION_NPARTS)
    if (TW_VERSION_NPARTS GREATER 1)
        list(GET TW_VERSION_PARTS 1 TW_COMMIT)
    endif()
endif()
if (NOT TW_BUILD_NUMBER)
    set(TW_BUILD_NUMBER 0)
endif()
if (NOT TW_COMMIT)
    set(TW_COMMIT "unknown")
endif()
if (TW_DIRTY)
    set(TW_COMMIT "${TW_COMMIT}+changes")
endif()
set(TW_VERSION_STRING "${PROJECT_VERSION}-TW${TW_BUILD_NUMBER}")
# ---- SonobusTW copy locked to one Mac ----
# cmake -DTW_LOCK_UUID=<that Mac's Hardware UUID> makes a SonobusTW that only opens on that Mac
# (package-mine.sh). Same app name and settings as the normal SonobusTW. Normal builds don't set it.
if (TW_LOCK_UUID)
    set(TW_VERSION_STRING "${TW_VERSION_STRING}-L")
    add_compile_definitions(TW_LOCK_UUID_STR="${TW_LOCK_UUID}")
    message(STATUS "SonobusTW locked to Mac ${TW_LOCK_UUID}")
endif()
# ---- SonobusTW trial copy (2-day unless -DTW_TRIAL_HOURS says otherwise) (e.g. SonobusTWv105TM) ----
# cmake -DTW_EXPIRES_AT=<seconds since 1970> -DTW_TRIAL_OF=<version number> makes a separate
# app, e.g. "SonobusTWv105TM", that stops working at that moment (by the computer's clock).
# Normal builds don't set it.
set(TW_APP_NAME "SonobusTW")
set(TW_BUNDLE_ID "com.Sonosaurus.SonobusTW")
if (TW_EXPIRES_AT)
    if (NOT TW_TRIAL_OF)
        set(TW_TRIAL_OF ${TW_BUILD_NUMBER})
    endif()
    set(TW_APP_NAME "SonobusTWv${TW_TRIAL_OF}TM")
    set(TW_BUNDLE_ID "com.Sonosaurus.SonobusTWv${TW_TRIAL_OF}TM")
    set(TW_VERSION_STRING "${PROJECT_VERSION}-TW${TW_TRIAL_OF}-TM")
    add_compile_definitions(TW_APP_DISPLAY_NAME="${TW_APP_NAME}")
    add_compile_definitions(TW_EXPIRES_AT_SECS=${TW_EXPIRES_AT})
    # how long it lasts, for its messages: -DTW_TRIAL_HOURS=120 -> "5-day", 36 -> "36-hour"
    if (NOT TW_TRIAL_HOURS)
        set(TW_TRIAL_HOURS 48)
    endif()
    math(EXPR TW_TRIAL_REM "${TW_TRIAL_HOURS} % 24")
    if (TW_TRIAL_REM EQUAL 0)
        math(EXPR TW_TRIAL_DAYS "${TW_TRIAL_HOURS} / 24")
        set(TW_TRIAL_LENGTH "${TW_TRIAL_DAYS}-day")
    else()
        set(TW_TRIAL_LENGTH "${TW_TRIAL_HOURS}-hour")
    endif()
    add_compile_definitions(TW_TRIAL_LENGTH="${TW_TRIAL_LENGTH}")
    message(STATUS "SonobusTW trial copy: ${TW_APP_NAME}, expires at ${TW_EXPIRES_AT}")
endif()
configure_file(Source/TWVersion.h.in ${CMAKE_BINARY_DIR}/generated/TWVersion.h)
file(WRITE ${CMAKE_BINARY_DIR}/tw-version-string.txt "${TW_VERSION_STRING}")   # for build-windows.bat
message(STATUS "SonobusTW version: ${TW_VERSION_STRING} (${TW_COMMIT})")


# If you've installed JUCE somehow (via a package manager, or directly using the CMake install
# target), you'll need to tell this project that it depends on the installed copy of JUCE. If you've
# included JUCE directly in your source tree (perhaps as a submodule), you'll need to tell CMake to
# include that subdirectory as part of the build.

# find_package(JUCE CONFIG REQUIRED)        # If you've installed JUCE to your system
# or


# By default we don't want Xcode schemes to be made for modules, etc
set(CMAKE_XCODE_GENERATE_SCHEME OFF)

# No ZERO_CHECK target (it helps bust cache for cmake)
set(CMAKE_SUPPRESS_REGENERATION true) 

# prevent install all
#set(CMAKE_SKIP_INSTALL_ALL_DEPENDENCY true)

# Adds all the module sources so they appear correctly in the IDE
# Must be set before JUCE is added as a sub-dir (or any targets are made)
# https://github.com/juce-framework/JUCE/commit/6b1b4cf7f6b1008db44411f2c8887d71a3348889
set_property(GLOBAL PROPERTY USE_FOLDERS YES)

# This is a failed attempt to bury ALL_BUILD in Targets/
# This should be called before any target is made
# Bug in Xcode? https://gitlab.kitware.com/cmake/cmake/-/issues/21383
set_property(GLOBAL PROPERTY PREDEFINED_TARGETS_FOLDER "Targets")

# Create a /Modules directory in the IDE with the JUCE Module code
option(JUCE_ENABLE_MODULE_SOURCE_GROUPS "Show all module sources in IDE projects" ON)


# include JUCE

add_subdirectory(deps/juce EXCLUDE_FROM_ALL )


juce_add_modules(deps/ff_meters)



set (FormatsToBuild VST3 Standalone)

# On Mac, a AU version will be built too
if (APPLE)
    list (APPEND FormatsToBuild AU)
endif()

# On Linux, LV2 will be built too
if (UNIX)
    list (APPEND FormatsToBuild LV2)
endif()

# If you are building a VST2 or AAX plugin, CMake needs to be told where to find these SDKs on your
# system. This setup should be done before calling `juce_add_plugin`.

#juce_set_vst2_sdk_path("../VST2_SDK")
#juce_set_aax_sdk_path("../AAX_SDK_2p3p2")


if (AAX_SDK_PATH)
    juce_set_aax_sdk_path (${AAX_SDK_PATH})
    
    if (APPLE OR (NOT ("${CMAKE_VS_PLATFORM_NAME}" STREQUAL "Win32")))
      list (APPEND FormatsToBuild AAX)
    endif()
endif()

if (VST2_SDK_PATH)
    juce_set_vst2_sdk_path (${VST2_SDK_PATH})
    list (APPEND FormatsToBuild VST)
endif()


set (MacPList "<plist version=\"1.0\">
<dict>
<key>CFBundleVersion</key>
<string>${BUILDVERSION}.${TW_BUILD_NUMBER}</string>
<key>CFBundleShortVersionString</key>
<string>${TW_VERSION_STRING}</string>
<key>CFBundleURLTypes</key>
<array>
     <dict>
         <key>CFBundleURLName</key>
         <string>net.sonobus</string>
         <key>CFBundleURLSchemes</key>
         <array>
              <string>sonobus</string>
         </array>
      </dict>
   </array>
<key>NSSpeechRecognitionUsageDescription</key>
<string>SonobusTW turns a song name you say into text, to call that song (the microphone button in Call a song).</string>
<key>NSAppleEventsUsageDescription</key>
<string>SonobusTW closes the web browser tab of the last song chart when you call a new one, so old charts don't use up memory.</string>
<key>NSAppTransportSecurity</key>
<dict>
     <key>NSAllowsArbitraryLoadsInWebContent</key>
     <true/>
</dict>
</dict>
</plist>")


# `juce_add_plugin` adds a static library target with the name passed as the first argument
# (AudioPluginExample here). This target is a normal CMake target, but has a lot of extra properties set
# up by default. As well as this shared code static library, this function adds targets for each of
# the formats specified by the FORMATS arguments. This function accepts many optional arguments.
# Check the readme at `docs/CMake API.md` in the JUCE repo for the full list.

function(sono_add_custom_plugin_target target_name product_name formats is_instrument plugincode)

   if (is_instrument)
        set (vst3cats Instrument Network)
        set (vst2cat "kPlugCategSynth")
    else()
        set (vst3cats Fx Network)        
        set (vst2cat "kPlugCategEffect")
   endif()

    juce_add_plugin("${target_name}"
        IS_SYNTH "${is_instrument}"
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COMPANY_NAME "Sonosaurus"
        BUNDLE_ID "${TW_BUNDLE_ID}"
        MICROPHONE_PERMISSION_ENABLED TRUE
        
        ICON_BIG "images/sonobus_icon_mac_1024.png"
        ICON_SMALL "images/sonobus_icon_mac_256.png"
        NEEDS_WEB_BROWSER FALSE
        VST2_CATEGORY "${vst2cat}"
        VST3_CATEGORIES "${vst3cats}"
        AAX_CATEGORY "AAX_ePlugInCategory_None"

	LV2URI "https://sonobus.net/lv2/sonobus"
	
        # mac settings
        HARDENED_RUNTIME_ENABLED TRUE
        HARDENED_RUNTIME_OPTIONS "com.apple.security.device.audio-input"
        PLIST_TO_MERGE "${MacPList}"
        AU_MAIN_TYPE "kAudioUnitType_MusicEffect"
        
        
        # other settings...
        PLUGIN_MANUFACTURER_CODE Sono
        PLUGIN_CODE ${plugincode}
        FORMATS ${formats}
        DESCRIPTION "SonobusTW - Network Audio"
        PRODUCT_NAME "${product_name}")

    juce_generate_juce_header("${target_name}")


    set (HEADER_INCLUDES
        deps/aoo/lib
        deps/aoo/deps
    )

    set (LIB_PATHS  "")

    set (PLAT_COMPILE_DEFS
        $<$<CONFIG:Debug>:LOGLEVEL=2>
        USE_CODEC_OPUS=1
        AOO_TIMEFILTER_CHECK=0
        AOO_STATIC)

    set(PlatSourceFiles
        Source/CrossPlatformUtils.h
        Source/TwVoice.h
        Source/TwVoiceOther.cpp
      )


    # platform specific stuff
    if (APPLE)
        list (APPEND HEADER_INCLUDES deps/mac/include)
        list (APPEND LIB_PATHS ${CMAKE_CURRENT_SOURCE_DIR}/deps/mac/lib)
        list (APPEND PlatSourceFiles  Source/CrossPlatformUtilsMac.mm)
        list (APPEND PlatSourceFiles  Source/TwVoiceMac.mm)   # SonobusTW TW304: say a song's name
    elseif (WIN32)
        list (APPEND HEADER_INCLUDES deps/windows ../asiosdk/common)
        # SonobusTW: ASIO only if Steinberg's ASIO SDK was unzipped next to this folder (as "asiosdk")
        if (NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../asiosdk/common/asio.h)
            set(TW_ASIO 0)
            message (WARNING "ASIO SDK not found at ../asiosdk - building WITHOUT ASIO (Windows Audio/WASAPI only)")
        endif()
        list (APPEND PlatSourceFiles  Source/CrossPlatformUtilsWindows.cpp)

	message (STATUS "Win generator platform is: ${CMAKE_VS_PLATFORM_NAME}" )
        if ("${CMAKE_VS_PLATFORM_NAME}" STREQUAL "Win32")
            list (APPEND LIB_PATHS
                $<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/deps/windows/Debug32>
                $<$<CONFIG:Release>:${CMAKE_CURRENT_SOURCE_DIR}/deps/windows/Release32>
            )
        else()
            list (APPEND LIB_PATHS
                $<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/deps/windows/Debug>
                $<$<CONFIG:Release>:${CMAKE_CURRENT_SOURCE_DIR}/deps/windows/Release>
            )
        endif()

        list (APPEND PLAT_COMPILE_DEFS
            _USE_MATH_DEFINES
            WINVER=0x0601
            _WIN32_WINNT=0x0601)
    else()
        # Linux
        list (APPEND PlatSourceFiles  Source/CrossPlatformUtilsLinux.cpp)
	list ( APPEND PLAT_COMPILE_DEFS
		JUCE_USE_MP3AUDIOFORMAT=1 )
    endif()



    set(SourceFiles
        ${PlatSourceFiles}
        Source/AutoUpdater.cpp
        Source/AutoUpdater.h
        Source/BeatToggleGrid.cpp
        Source/BeatToggleGrid.h
        Source/ChannelGroup.cpp
        Source/ChannelGroup.h
        Source/ChannelGroupsView.cpp
        Source/ChannelGroupsView.h
        Source/ChatView.cpp
        Source/ChatView.h
        Source/CompressorView.h
        Source/ConnectView.cpp
        Source/ConnectView.h
        Source/DebugLogC.h
        Source/EffectParams.cpp
        Source/EffectParams.h
        Source/EffectsBaseView.h
        Source/ExpanderView.h
        Source/GenericItemChooser.cpp
        Source/GenericItemChooser.h
        Source/JitterBufferMeter.cpp
        Source/JitterBufferMeter.h
        Source/LatencyMatchView.cpp
        Source/LatencyMatchView.h
        Source/LatencyMeasurer.cpp
        Source/LatencyMeasurer.h
        Source/LevelMeterLookAndFeelMethods.h
        Source/LocalLatencyMeasurer.h
        Source/MVerb.h
        Source/Metronome.cpp
        Source/Metronome.h
        Source/MonitorDelayView.h
        Source/OptionsView.cpp
        Source/OptionsView.h
        Source/ParametricEqView.h
        Source/PeersContainerView.cpp
        Source/PeersContainerView.h
        Source/PolarityInvertView.h
        Source/RandomSentenceGenerator.cpp
        Source/RandomSentenceGenerator.h
        Source/ReverbSendView.h
        Source/ReverbView.h
        Source/RunCumulantor.cpp
        Source/RunCumulantor.h
        Source/RunningCumulant.h
        Source/SampleEditView.cpp
        Source/SampleEditView.h
        Source/SonoCallOutBox.cpp
        Source/SonoCallOutBox.h
        Source/SonoChoiceButton.cpp
        Source/SonoChoiceButton.h
        Source/SonoDrawableButton.cpp
        Source/SonoDrawableButton.h
        Source/SonoLookAndFeel.cpp
        Source/SonoLookAndFeel.h
        Source/TWTheme.h
        Source/TwGraphicEq.h
        Source/TwGraphicEqView.h
        Source/SonoMultiStateDrawableButton.cpp
        Source/SonoMultiStateDrawableButton.h
        Source/SonoPlaybackProgressButton.cpp
        Source/SonoPlaybackProgressButton.h
        Source/SonoStandaloneFilterApp.cpp
        Source/SonoStandaloneFilterWindow.h
        Source/SonoTextButton.cpp
        Source/SonoTextButton.h
        Source/SonoUtility.h
        Source/Soundboard.cpp
        Source/Soundboard.h
        Source/SoundboardButtonColors.h
        Source/SoundboardChannelProcessor.cpp
        Source/SoundboardChannelProcessor.h
        Source/SoundboardEditView.cpp
        Source/SoundboardEditView.h
        Source/SoundboardProcessor.cpp
        Source/SoundboardProcessor.h
        Source/ConnectWhosHere.cpp
        Source/ConnectWhosHere.h
        Source/GeoLocator.cpp
        Source/GeoLocator.h
        Source/CountryFlags.cpp
        Source/CountryFlags.h
        Source/CountryList.h
        Source/Instruments.cpp
        Source/Instruments.h
        Source/IdentityPicker.cpp
        Source/IdentityPicker.h
        Source/SonobusTWJamulus.cpp
        Source/SonobusTWLeader.cpp
        Source/SonobusTWRoomLimit.cpp
        Source/SonobusTWSong.cpp
        Source/SonobusTWEar.cpp
        Source/PeekClient.cpp
        Source/PeekClient.h
        Source/SessionsView.cpp
        Source/SessionsView.h
        Source/SoundboardView.cpp
        Source/SoundboardView.h
        Source/SoundSampleButtonColourPicker.cpp
        Source/SoundSampleButtonColourPicker.h
        Source/SonobusPluginEditor.cpp
        Source/SonobusPluginEditor.h
        Source/SonobusPluginProcessor.cpp
        Source/SonobusPluginProcessor.h
        Source/SonobusTypes.h
        Source/SuggestNewGroupView.cpp
        Source/SuggestNewGroupView.h
        Source/VDONinjaView.h
        Source/VersionInfo.cpp
        Source/VersionInfo.h
        Source/WaveformTransportComponent.h
        Source/faustCompressor.h
        Source/faustExpander.h
        Source/faustLimiter.h
        Source/faustParametricEQ.h
        Source/mtdm.h
        Source/zitaRev.h
    )
    set(AOOSourceFiles        
        deps/aoo/lib/src/SLIP.hpp
        deps/aoo/lib/src/client.cpp
        deps/aoo/lib/src/client.hpp
        deps/aoo/lib/src/codec_opus.cpp
        deps/aoo/lib/src/codec_pcm.cpp
        deps/aoo/lib/src/common.cpp
        deps/aoo/lib/src/common.hpp
        deps/aoo/lib/src/lockfree.hpp
        deps/aoo/lib/src/net_utils.cpp
        deps/aoo/lib/src/net_utils.hpp
        deps/aoo/lib/src/server.cpp
        deps/aoo/lib/src/server.hpp
        deps/aoo/lib/src/sink.cpp
        deps/aoo/lib/src/sink.hpp
        deps/aoo/lib/src/source.cpp
        deps/aoo/lib/src/source.hpp
        deps/aoo/lib/src/sync.cpp
        deps/aoo/lib/src/sync.hpp
        deps/aoo/lib/src/time.cpp
        deps/aoo/lib/src/time.hpp
        deps/aoo/lib/src/time_dll.hpp
        deps/aoo/lib/aoo/aoo.h
        deps/aoo/lib/aoo/aoo.hpp
        deps/aoo/lib/aoo/aoo_net.h
        deps/aoo/lib/aoo/aoo_net.hpp
        deps/aoo/lib/aoo/aoo_opus.h
        deps/aoo/lib/aoo/aoo_pcm.h
        deps/aoo/lib/aoo/aoo_types.h
        deps/aoo/lib/aoo/aoo_utils.hpp
        
        deps/aoo/deps/md5/md5.c
        deps/aoo/deps/md5/md5.h
        deps/aoo/deps/oscpack/osc/OscOutboundPacketStream.cpp
        deps/aoo/deps/oscpack/osc/OscPrintReceivedElements.cpp
        deps/aoo/deps/oscpack/osc/OscReceivedElements.cpp
        deps/aoo/deps/oscpack/osc/OscTypes.cpp
        deps/aoo/deps/oscpack/osc/MessageMappingOscPacketListener.h
        deps/aoo/deps/oscpack/osc/OscException.h
        deps/aoo/deps/oscpack/osc/OscHostEndianness.h
        deps/aoo/deps/oscpack/osc/OscOutboundPacketStream.h
        deps/aoo/deps/oscpack/osc/OscPacketListener.h
        deps/aoo/deps/oscpack/osc/OscPrintReceivedElements.h
        deps/aoo/deps/oscpack/osc/OscReceivedElements.h
        deps/aoo/deps/oscpack/osc/OscTypes.h
    )

    target_sources("${target_name}" PRIVATE 
           ${SourceFiles} 
           ${AOOSourceFiles}
       )

    # No, we don't want our source buried in extra nested folders
    set_target_properties("${target_name}" PROPERTIES FOLDER "")

    # The source tree should uhhh, still look like the source tree, yo
    source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/Source PREFIX "" FILES ${SourceFiles})
    source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/deps/aoo PREFIX "aoo" FILES ${AOOSourceFiles})

    # Move the INTERFACE auto-created JUCE library stuff into its own folder
    source_group("JUCE Library Code" REGULAR_EXPRESSION "juce_")


    #target_include_directories("${target_name}"
    #        INTERFACE
    #            $<TARGET_PROPERTY:"${target_name}",INCLUDE_DIRECTORIES>)

    

    target_include_directories("${target_name}"
        PUBLIC
        ${HEADER_INCLUDES}
        ${CMAKE_BINARY_DIR}/generated
    )


    # Require at least C++17 to build `my_target`
    target_compile_features("${target_name}" PRIVATE cxx_std_17)
        

    # This cleans up the folder organization, especially on Xcode.
    # It tucks the Plugin varieties into a "Targets" folder and generate an Xcode Scheme manually
    # Xcode scheme generation is turned off globally to limit noise from other targets
    # The non-hacky way of doing this is via the global PREDEFINED_TARGETS_FOLDER property
    # However that doesn't seem to be working in Xcode
    # Not all plugin types (au, vst) available on each build type (win, macos, linux)
    foreach(target ${formats} "All")
        if(TARGET ${target_name}_${target})
            set_target_properties(${target_name}_${target} PROPERTIES
                # Tuck the actual plugin targets into a folder where they won't bother us
                FOLDER "Targets"
            
                # MacOS only: Sets the default executable that Xcode will open on build
                # For this exact path to to work, manually build the AudioPluginHost.xcodeproj in the JUCE subdir 
                # XCODE_SCHEME_EXECUTABLE "${CMAKE_CURRENT_SOURCE_DIR}/deps/juce/extras/AudioPluginHost/Builds/MacOSX/build/Debug/AudioPluginHost.app"
            
                # Let us build the target in Xcode 
                XCODE_GENERATE_SCHEME ON)
        endif()
    endforeach()
    
    
    target_compile_definitions("${target_name}"
        PUBLIC
        JUCE_WEB_BROWSER=1   # SonobusTW TW136: the Lounge Songs window
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
	JUCE_USE_WINDOWS_MEDIA_FORMAT=1
        JUCE_LOAD_CURL_SYMBOLS_LAZILY=1
        JUCE_ASIO=${TW_ASIO}
        JUCE_WASAPI=1
        JUCE_DIRECTSOUND=0
        JUCE_JACK=1
        JUCE_ALSA=1
        JUCE_USE_ANDROID_OBOE=1
        JUCE_USE_OBOE_STABILIZED_CALLBACK=1
        JUCE_LOAD_CURL_SYMBOLS_LAZILY=1
        FF_AUDIO_ALLOW_ALLOCATIONS_IN_MEASURE_BLOCK=0
        SONOBUS_BUILD_VERSION="${VERSION}"
        ${PLAT_COMPILE_DEFS} )

    # SonobusTW TW188: Windows web pages (Chart, Lounge Songs) in Microsoft Edge's engine.
    # -DTW_WEBVIEW2_DIR=<the unzipped Microsoft.Web.WebView2 NuGet package> turns it on;
    # ship build/native/x64/WebView2Loader.dll next to the .exe.
    if (WIN32 AND TW_WEBVIEW2_DIR)
        target_compile_definitions("${target_name}" PUBLIC JUCE_USE_WIN_WEBVIEW2=1)
        target_include_directories("${target_name}" PUBLIC "${TW_WEBVIEW2_DIR}/build/native/include")
        message(STATUS "SonobusTW: Edge web engine (WebView2) from ${TW_WEBVIEW2_DIR}")
    endif()

    juce_add_binary_data("${target_name}_SBData" SOURCES
        Source/wordmaker.g
        Source/GoNotoKurrent-Regular.ttf
        Source/fonts/Ultra-Regular.ttf
        Source/fonts/ZillaSlab-Regular.ttf
        Source/fonts/ZillaSlab-Bold.ttf
        Source/fonts/PathwayGothicOne-Regular.ttf
        Source/fonts/KaushanScript-Regular.ttf
        Source/fonts/TitanOne-Regular.ttf
        Source/art/trumpeter.jpg
        Source/art/stevie-1975.jpg
        Source/art/ledzeppelin.jpg
	Source/DejaVuSans.ttf
        localization/localized_de.txt
        localization/localized_es.txt
        localization/localized_fr.txt
        localization/localized_it.txt
        localization/localized_ja.txt
        localization/localized_nl.txt
        localization/localized_pt-br.txt
        localization/localized_pt-pt.txt
        localization/localized_ko.txt
        localization/localized_ru.txt
        localization/localized_zh-hans.txt
        images/arrow-up-narrow.svg
        images/arrow-down-narrow.svg
        images/dots.svg
        images/bar_click.wav
        images/beat_click.wav
        images/chat.svg
        images/chat_dots.svg
        images/checkmark.svg
        images/chevron_forward.svg
        images/continue.svg
        images/copy_icon.svg
        images/dice_icon_128.png
        images/dispfull.svg
        images/dispminimal.svg
        images/dots.svg
        images/dots_icon.png
        images/dots_menu.png
        images/expand_arrow_active.svg
        images/expand_arrow_inactive.svg
        images/eyedropper.svg
        images/eye.svg
        images/eye-off.svg
        images/folder_icon.svg
        images/hear-others.svg
        images/hold.svg
        images/incoming_allowed.svg
        images/incoming_allowed_active.svg
        images/incoming_disallowed.svg
        images/keyboard.svg
        images/keyboard_disabled.svg
        images/keypad-num-disabled.svg
        images/keypad-num.svg
        images/lgc_bar.wav
        images/link.svg
        images/link_all.svg
        images/link_up.svg
        images/list_icon1.png
        images/loop_icon.svg
        images/loop_off_icon.png
        images/met.svg
        images/mic.svg
        images/mic_disabled.svg
        images/mic_pointing.svg
        images/mesg-unread.svg
        images/move_updown.svg
        images/mute-others.svg
        images/network.svg
        images/oneshot.svg
        images/outgoing_allowed.svg
        images/outgoing_allowed_active.svg
        images/outgoing_disallowed.svg
        images/paste_icon.svg
        images/pause_icon.svg
        images/people.png
        images/people.svg
        images/person.png
        images/person.svg
        images/play_back_to_back.svg
        images/play_icon.svg
        images/play_simultaneous.svg
        images/play_background.svg
        images/plus_icon.svg
        images/power.svg
        images/power_sel.svg
        images/record.svg
        images/record_active.svg
        images/record_active_alt.svg
        images/rectape.svg
        images/reset_buffer_icon.svg
        images/send.svg
        images/send_group.svg
        images/send_group_small.svg
        images/replay_icon.svg
        images/settings_icon.svg
        images/skipback_icon.svg
        images/skipforward_icon.svg
        images/sonobus_logo_96.png
        data/geoip-ipv4.bin.gz
        data/flags.bin
        images/instruments/inst_ebass.svg
        images/instruments/inst_ubass.svg
        images/instruments/inst_violin.svg
        images/instruments/inst_eguitar.svg
        images/instruments/inst_aguitar.svg
        images/instruments/inst_keys.svg
        images/instruments/inst_drums.svg
        images/instruments/inst_perc.svg
        images/instruments/inst_vocals.svg
        images/instruments/inst_trumpet.svg
        images/instruments/inst_sax.svg
        images/instruments/inst_accordion.svg
        images/instruments/inst_bassoon.svg
        images/instruments/inst_flute.svg
        images/instruments/inst_harmonica.svg
        images/sonobus_title_small.png
        images/soundboard.svg
        images/speaker.svg
        images/speaker_disabled.svg
        images/speaker_disabled_grey.svg
        images/stop.svg
        images/toggle.svg
        images/triangle_disclosure.svg
        images/triangle_disclosure_right.svg
        images/urei_main.wav
        images/videocam-outline.svg
        images/x_icon.svg
    )

    set_target_properties(${target_name}_SBData PROPERTIES FOLDER "Targets")

    if (UNIX AND NOT APPLE)
       target_compile_options("${target_name}_SBData"
         PRIVATE
         -fPIC
       )

       # SonobusTW: the Lounge Songs window uses JUCE's web browser (JUCE_WEB_BROWSER=1). On Linux,
       # JUCE needs the GTK/WebKit headers to build it, but loads those libraries only when the
       # window opens - so we only use the headers here, and the app still starts on PCs without them.
       find_package(PkgConfig REQUIRED)
       pkg_check_modules(TW_WEBVIEW_HDRS QUIET webkit2gtk-4.0 gtk+-x11-3.0)
       if (NOT TW_WEBVIEW_HDRS_FOUND)
         message(FATAL_ERROR "Please install libwebkit2gtk-4.0-dev and libgtk-3-dev (needed to build the Lounge Songs window)")
       endif()
       target_include_directories("${target_name}" PRIVATE ${TW_WEBVIEW_HDRS_INCLUDE_DIRS})

       find_library(OPUS_LIB opus)
       if (NOT OPUS_LIB)
	 message(FATAL_ERROR "opus library not found, please install libopus develop package")
       endif()

       if (JUCE_LINUX_TARGET_ARCHITECTURE MATCHES "arm" )
          message(STATUS "ARM platform, adding -march=native")
          target_compile_options(${target_name} PUBLIC
           -march=native
          )
       endif()
     
       if (TARGET ${target_name}_Standalone)
           # make linux executable all lower case
           string(TOLOWER ${target_name} tmptargname)

           set_target_properties("${target_name}_Standalone"
	     PROPERTIES
	       OUTPUT_NAME ${tmptargname}
           )
       endif()

   endif()


    target_link_directories("${target_name}" INTERFACE
        ${LIB_PATHS}
    )

    target_link_libraries("${target_name}" 
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
	    juce::juce_cryptography
            juce::juce_audio_plugin_client
            
            ff_meters
            
            ${target_name}_SBData

            opus
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
        #   juce::juce_recommended_warning_flags
        )
    if (APPLE)
        # SonobusTW TW304: Apple's speech recognition (Call a song's microphone button)
        target_link_libraries("${target_name}" PUBLIC "-framework Speech" "-framework AVFoundation")
    endif()
            
endfunction()

# most of the targets
sono_add_custom_plugin_target(SonoBus ${TW_APP_NAME} "${FormatsToBuild}" FALSE  "NBus")

# Mobile targets
#sono_add_custom_plugin_target(SonoBusMobile "AUv3 Standalone" FALSE "NBus")

# add VSTi target
sono_add_custom_plugin_target(SonoBusInst "SonoBusInstrument" "VST3" TRUE  "IBus")

