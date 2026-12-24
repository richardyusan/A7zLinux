cmake_minimum_required(VERSION 3.22)
project(a7zlinux VERSION 26.06 LANGUAGES C CXX)

# 7zFM and 7zG  : GUI programs. Qt 6 is required
# 7z.so         : all formats and methods. It's built with original makefile of 7-Zip
# 7zCon.sfx     : self-extracting module for Linux

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

include(GNUInstallDirs)
include(ProcessorCount)
find_package(Qt6 REQUIRED COMPONENTS Widgets DBus)
find_package(Threads REQUIRED)

set(A7Z_LIB_DIR ${CMAKE_INSTALL_LIBDIR}/a7zlinux)
set(W CPP/Windows)
set(Z CPP/7zip)
set(FM CPP/7zip/UI/FileManager)
set(GUI CPP/7zip/UI/GUI)
set(UI CPP/7zip/UI/Common)
set(Q CPP/Qt)

# ---------- files of both programs ----------

set(COMMON_SRC
  C/7zCrc.c C/7zCrcOpt.c C/Alloc.c C/CpuArch.c C/Sort.c C/Threads.c

  CPP/Common/DynLimBuf.cpp
  CPP/Common/IntToString.cpp
  CPP/Common/Lang.cpp
  CPP/Common/MyString.cpp
  CPP/Common/MyVector.cpp
  CPP/Common/MyWindows.cpp
  CPP/Common/NewHandler.cpp
  CPP/Common/StringConvert.cpp
  CPP/Common/StringToInt.cpp
  CPP/Common/UTFConvert.cpp
  CPP/Common/Wildcard.cpp

  ${W}/DLL.cpp
  ${W}/ErrorMsg.cpp
  ${W}/FileDir.cpp
  ${W}/FileFind.cpp
  ${W}/FileIO.cpp
  ${W}/FileLink.cpp
  ${W}/FileName.cpp
  ${W}/PropVariant.cpp
  ${W}/PropVariantConv.cpp
  ${W}/PropVariantUtils.cpp
  ${W}/Registry.cpp
  ${W}/ResourceString.cpp
  ${W}/Synchronization.cpp
  ${W}/System.cpp
  ${W}/SystemInfo.cpp
  ${W}/TimeUtils.cpp
  ${W}/Window.cpp
  ${W}/Control/ComboBox.cpp
  ${W}/Control/Dialog.cpp
  ${W}/Control/ListView.cpp

  ${Z}/Common/CreateCoder.cpp
  ${Z}/Common/FilePathAutoRename.cpp
  ${Z}/Common/FileStreams.cpp
  ${Z}/Common/FilterCoder.cpp
  ${Z}/Common/LimitedStreams.cpp
  ${Z}/Common/MethodProps.cpp
  ${Z}/Common/ProgressUtils.cpp
  ${Z}/Common/PropId.cpp
  ${Z}/Common/StreamObjects.cpp
  ${Z}/Common/StreamUtils.cpp
  ${Z}/Common/UniqBlocks.cpp
  ${Z}/Archive/Common/ItemNameUtils.cpp
  ${Z}/Compress/CopyCoder.cpp

  ${UI}/ArchiveExtractCallback.cpp
  ${UI}/ArchiveOpenCallback.cpp
  ${UI}/DefaultName.cpp
  ${UI}/EnumDirItems.cpp
  ${UI}/ExtractingFilePath.cpp
  ${UI}/HashCalc.cpp
  ${UI}/LoadCodecs.cpp
  ${UI}/OpenArchive.cpp
  ${UI}/PropIDUtils.cpp
  ${UI}/SetProperties.cpp
  ${UI}/SortUtils.cpp
  ${UI}/UpdateAction.cpp
  ${UI}/UpdateCallback.cpp
  ${UI}/UpdatePair.cpp
  ${UI}/UpdateProduce.cpp
  ${UI}/WorkDir.cpp
  ${UI}/ZipRegistry.cpp

  ${FM}/BrowseDialog.cpp
  ${FM}/ComboDialog.cpp
  ${FM}/EditDialog.cpp
  ${FM}/ExtractCallback.cpp
  ${FM}/FormatUtils.cpp
  ${FM}/LangUtils.cpp
  ${FM}/ListViewDialog.cpp
  ${FM}/MemDialog.cpp
  ${FM}/OpenCallback.cpp
  ${FM}/OverwriteDialog.cpp
  ${FM}/PasswordDialog.cpp
  ${FM}/ProgramLocation.cpp
  ${FM}/ProgressDialog2.cpp
  ${FM}/PropertyName.cpp
  ${FM}/RegistryUtils.cpp
  ${FM}/SplitUtils.cpp
  ${FM}/StringUtils.cpp
  ${FM}/SysIconUtils.cpp

  CPP/7zip/UI/Explorer/MyMessages.cpp
  ${GUI}/HashGUI.cpp
  ${GUI}/UpdateCallbackGUI2.cpp
)

# ---------- Win32 API over Qt ----------

set(QT_SRC
  ${Q}/HelpWindow.cpp
  ${Q}/LinuxMounts.cpp
  ${Q}/Main.cpp
  ${Q}/QwBars.cpp
  ${Q}/QwControls.cpp
  ${Q}/QwCore.cpp
  ${Q}/QwDesktop.cpp
  ${Q}/QwDialog.cpp
  ${Q}/QwIcons.cpp
  ${Q}/QwListView.cpp
  ${Q}/QwMenu.cpp
  ${Q}/QwRegistry.cpp
  ${Q}/QwStyle.cpp
  ${Q}/QwTheme.cpp ${Q}/QwNative.cpp
  ${Q}/QwSystem.cpp
  ${Q}/Resources_gen.cpp
  ${Q}/a7zlinux.qrc
)
set_source_files_properties(
  ${Q}/HelpWindow.cpp ${Q}/PanelDragQt.cpp ${Q}/FileAssocLinux.cpp
  ${Q}/QwBars.cpp ${Q}/QwControls.cpp ${Q}/QwCore.cpp ${Q}/QwDesktop.cpp ${Q}/QwDialog.cpp
  ${Q}/QwIcons.cpp ${Q}/QwListView.cpp ${Q}/QwMenu.cpp ${Q}/QwRegistry.cpp ${Q}/QwStyle.cpp ${Q}/QwTheme.cpp ${Q}/QwNative.cpp
  ${Q}/QwSystem.cpp
  PROPERTIES COMPILE_DEFINITIONS QT_NO_KEYWORDS)

add_library(a7zgui STATIC ${COMMON_SRC} ${QT_SRC})
target_include_directories(a7zgui PUBLIC ${Q}/include)
target_compile_definitions(a7zgui PUBLIC
  Z7_QT_GUI UNICODE _UNICODE Z7_LANG Z7_EXTERNAL_CODECS
  NDEBUG _REENTRANT _FILE_OFFSET_BITS=64 _LARGEFILE_SOURCE)
target_link_libraries(a7zgui PUBLIC Qt6::Widgets Qt6::DBus Threads::Threads ${CMAKE_DL_LIBS})

# ---------- 7zFM ----------

add_executable(7zFM
  CPP/Common/CRC.cpp # it has static initializer. So it must not be in static library
  CPP/Common/Random.cpp

  ${W}/FileSystem.cpp
  ${W}/Menu.cpp
  ${W}/Control/PropertyPage.cpp
  ${W}/Control/Window2.cpp

  ${UI}/ArchiveName.cpp

  CPP/7zip/UI/Explorer/ContextMenu.cpp


  ${FM}/AboutDialog.cpp
  ${FM}/App.cpp
  ${FM}/BrowseDialog2.cpp
  ${FM}/ClassDefs.cpp
  ${FM}/CopyDialog.cpp
  ${FM}/EditPage.cpp
  ${FM}/FileFolderPluginOpen.cpp
  ${FM}/FilePlugins.cpp
  ${FM}/FM.cpp
  ${FM}/FoldersPage.cpp
  ${FM}/FSDrives.cpp
  ${FM}/FSFolder.cpp
  ${FM}/FSFolderCopy.cpp
  ${FM}/LangPage.cpp
  ${FM}/LinkDialog.cpp
  ${FM}/MenuPage.cpp
  ${FM}/MessagesDialog.cpp
  ${FM}/MyLoadMenu.cpp
  ${FM}/OptionsDialog.cpp
  ${FM}/Panel.cpp
  ${FM}/PanelCopy.cpp
  ${FM}/PanelCrc.cpp
  ${FM}/PanelFolderChange.cpp
  ${FM}/PanelItemOpen.cpp
  ${FM}/PanelItems.cpp
  ${FM}/PanelKey.cpp
  ${FM}/PanelListNotify.cpp
  ${FM}/PanelMenu.cpp
  ${FM}/PanelOperations.cpp
  ${FM}/PanelSelect.cpp
  ${FM}/PanelSort.cpp
  ${FM}/PanelSplitFile.cpp
  ${FM}/RootFolder.cpp
  ${FM}/SettingsPage.cpp
  ${FM}/SplitDialog.cpp
  ${FM}/SystemPage.cpp
  ${FM}/TextPairs.cpp
  ${FM}/UpdateCallback100.cpp
  ${FM}/ViewSettings.cpp

  CPP/7zip/UI/Agent/Agent.cpp
  CPP/7zip/UI/Agent/AgentOut.cpp
  CPP/7zip/UI/Agent/AgentProxy.cpp
  CPP/7zip/UI/Agent/ArchiveFolder.cpp
  CPP/7zip/UI/Agent/ArchiveFolderOpen.cpp
  CPP/7zip/UI/Agent/ArchiveFolderOut.cpp
  CPP/7zip/UI/Agent/UpdateCallbackAgent.cpp

  ${Q}/CompressCallLinux.cpp
  ${Q}/FileAssocLinux.cpp
  ${Q}/ShellMenu.cpp
  ${Q}/PanelDragQt.cpp
)
target_link_libraries(7zFM PRIVATE a7zgui)

# ---------- 7zG ----------

add_executable(7zG
  CPP/Common/CRC.cpp
  CPP/Common/CommandLineParser.cpp
  CPP/Common/ListFileUtils.cpp

  ${Z}/Common/MultiOutStream.cpp
  ${Z}/Archive/Common/OutStreamWithCRC.cpp

  ${UI}/ArchiveCommandLine.cpp
  ${UI}/Bench.cpp
  ${UI}/Extract.cpp
  ${UI}/TempFiles.cpp
  ${UI}/Update.cpp

  ${GUI}/BenchmarkDialog.cpp
  ${GUI}/CompressDialog.cpp
  ${GUI}/ExtractDialog.cpp
  ${GUI}/ExtractGUI.cpp
  ${GUI}/GUI.cpp
  ${GUI}/UpdateCallbackGUI.cpp
  ${GUI}/UpdateGUI.cpp
)
target_link_libraries(7zG PRIVATE a7zgui)

# ---------- 7z.so and SFX module ----------

ProcessorCount(NUM_CPUS)
if(NUM_CPUS EQUAL 0)
  set(NUM_CPUS 1)
endif()
file(GLOB_RECURSE ENGINE_FILES C/*.c C/*.h Asm/*.asm
  CPP/7zip/Archive/*.cpp CPP/7zip/Archive/*.h
  CPP/7zip/Compress/*.cpp CPP/7zip/Compress/*.h
  CPP/7zip/Crypto/*.cpp CPP/7zip/Crypto/*.h
  CPP/7zip/Common/*.cpp CPP/7zip/Common/*.h)

function(add_7zip_bundle target dir result dest)
  set(out ${CMAKE_BINARY_DIR}/engine/${target})
  add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/bin/${dest}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/bin ${out}
    COMMAND make -f makefile.gcc -j${NUM_CPUS} O=${out} CC=${CMAKE_C_COMPILER} CXX=${CMAKE_CXX_COMPILER}
    COMMAND ${CMAKE_COMMAND} -E copy ${out}/${result} ${CMAKE_BINARY_DIR}/bin/${dest}
    COMMAND ${CMAKE_STRIP} ${CMAKE_BINARY_DIR}/bin/${dest}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/CPP/7zip/Bundles/${dir}
    DEPENDS ${ENGINE_FILES}
    COMMENT "Building ${dest}"
    VERBATIM)
  add_custom_target(${target} ALL DEPENDS ${CMAKE_BINARY_DIR}/bin/${dest})
endfunction()

add_7zip_bundle(engine Format7zF 7z.so 7z.so)
add_7zip_bundle(sfx SFXCon 7zCon 7zCon.sfx)

# it's possible to start the programs from the build folder
add_custom_target(rundir ALL
  COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_SOURCE_DIR}/Lang ${CMAKE_BINARY_DIR}/bin/Lang
  COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_SOURCE_DIR}/CPP/Qt/Help ${CMAKE_BINARY_DIR}/bin/Help
  VERBATIM)

# ---------- installation ----------

set(A7Z_FULL_DIR ${CMAKE_INSTALL_FULL_LIBDIR}/a7zlinux)
if(CMAKE_INSTALL_PREFIX STREQUAL "/usr")
  # we don't need the subfolder of architecture for programs
  set(A7Z_LIB_DIR lib/a7zlinux)
  set(A7Z_FULL_DIR /usr/lib/a7zlinux)
endif()
set(A7Z_DOC_DIR ${CMAKE_INSTALL_DATADIR}/doc/a7zlinux)

install(TARGETS 7zFM 7zG RUNTIME DESTINATION ${A7Z_LIB_DIR})
install(FILES ${CMAKE_BINARY_DIR}/bin/7z.so ${CMAKE_BINARY_DIR}/bin/7zCon.sfx DESTINATION ${A7Z_LIB_DIR})
install(DIRECTORY Lang DESTINATION ${A7Z_LIB_DIR})
install(DIRECTORY CPP/Qt/Help DESTINATION ${A7Z_LIB_DIR})

# commands: 7zFM 7zG a7zlinux
file(RELATIVE_PATH A7Z_REL_DIR ${CMAKE_INSTALL_FULL_BINDIR} ${A7Z_FULL_DIR})
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/links)
foreach(name 7zFM 7zG)
  file(CREATE_LINK ${A7Z_REL_DIR}/${name} ${CMAKE_BINARY_DIR}/links/${name} SYMBOLIC)
endforeach()
file(CREATE_LINK ${A7Z_REL_DIR}/7zFM ${CMAKE_BINARY_DIR}/links/a7zlinux SYMBOLIC)
install(DIRECTORY ${CMAKE_BINARY_DIR}/links/ DESTINATION ${CMAKE_INSTALL_BINDIR})

configure_file(Linux/a7zlinux.desktop.in a7zlinux.desktop @ONLY)
configure_file(Linux/a7zlinux-menu.py.in a7zlinux-menu.py @ONLY)
install(FILES ${CMAKE_BINARY_DIR}/a7zlinux.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES Linux/a7zlinux.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages)
install(DIRECTORY Linux/icons DESTINATION ${CMAKE_INSTALL_DATADIR})
foreach(fm nautilus nemo caja)
  install(FILES ${CMAKE_BINARY_DIR}/a7zlinux-menu.py DESTINATION ${CMAKE_INSTALL_DATADIR}/${fm}-python/extensions)
endforeach()

execute_process(COMMAND gzip -9 -n -c ${CMAKE_SOURCE_DIR}/Linux/changelog OUTPUT_FILE ${CMAKE_BINARY_DIR}/changelog.gz)
install(FILES Linux/copyright DOC/License.txt DOC/readme.txt CPP/Qt/res/fonts/OFL.txt
  ${CMAKE_BINARY_DIR}/changelog.gz DESTINATION ${A7Z_DOC_DIR})

# ---------- cpack -G DEB ----------

set(CPACK_PACKAGE_NAME a7zlinux)
# the version of package (26.06-1) is from first line of changelog
file(STRINGS Linux/changelog A7Z_CHANGELOG LIMIT_COUNT 1)
if(NOT A7Z_CHANGELOG MATCHES "^a7zlinux \\(${PROJECT_VERSION}-([0-9]+)\\) ")
  message(FATAL_ERROR "Linux/changelog must start with: a7zlinux (${PROJECT_VERSION}-N)")
endif()
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_DEBIAN_PACKAGE_RELEASE ${CMAKE_MATCH_1})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS Linux/changelog)
set(CPACK_PACKAGE_CONTACT "Richard <37256826+richardyusan@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "7-Zip File Manager with original GUI for Linux")
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "A7zLinux is unofficial port of 7-Zip. The GUI looks and works like the
GUI of 7-Zip for Windows.
.
Packing / unpacking: 7z, XZ, BZIP2, GZIP, TAR, ZIP and WIM.
Unpacking only: APFS, AR, ARJ, CAB, CHM, CPIO, DMG, EXT, FAT, ISO, LZH,
LZMA, NTFS, RAR, RPM, SquashFS, VHD, XAR, Z, ZSTD and other formats.")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION utils)
set(CPACK_DEBIAN_PACKAGE_PRIORITY optional)
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/richardyusan/a7zlinux")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "shared-mime-info, qt6-qpa-plugins")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "python3-nautilus, libqt6svg6, qt6-gtk-platformtheme, xdg-utils, xwayland")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)
set(CPACK_GENERATOR DEB)
include(CPack)
