# The name of our project is "VVV". CMakeLists files in this project can
# refer to the root source directory of the project as ${VVV_SOURCE_DIR} and
# to the root binary directory of the project as ${VVV_BINARY_DIR}.
cmake_minimum_required (VERSION 3.20)
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
  set( CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "" )
endif()
project (VVV)

# defines BUILD_TESTING and enable_testing() for the helper tests (src/CMakeLists.txt)
include( CTest )

set( CMAKE_CXX_STANDARD 17 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )

# MSVC: let cl.exe compile several translation units in parallel (/MP). The
# dependency chain of the targets is mostly serial, so most of the wall time
# is spent compiling inside one project — without this only one core works.
if(MSVC)
  add_compile_options( /MP )
endif()

# install() below uses absolute destinations for the desktop entry and icons;
# normalize them (CMP0177) instead of warning on every configure.
if( POLICY CMP0177 )
  cmake_policy( SET CMP0177 NEW )
endif()

add_subdirectory( src ) 

# Keep these in sync with CUtils::applicationVersion (src/utils.cpp) and the
# version resource in src/vvv.rc.
set( CPACK_PACKAGE_VERSION_MAJOR 2 )
set( CPACK_PACKAGE_VERSION_MINOR 0 )
set( CPACK_PACKAGE_VERSION_PATCH 0 )
# CPack builds CPACK_PACKAGE_VERSION from major/minor/patch only, so set the
# full four-part version explicitly to match the application.
set( CPACK_PACKAGE_VERSION "2.0.0.0" )
set( CPACK_STRIP_FILES TRUE )

# Debian package (Linux). The bundled Firebird 5 runtime, the Firebird 2.5
# conversion helper and TagLib travel with the program; wxGTK is the only
# non-base system dependency (it brings GTK 3 with it). The version floors follow from
# the Ubuntu 24.04 build baseline: glibc 2.39, GCC 14, and `_GNU_SOURCE`
# redirecting strtol to the C23 entry points. Builds are installed under
# /opt/evvvolved; the desktop entry and icons live in /usr/share (see the
# "desktop" component in src/CMakeLists.txt).
if( UNIX AND NOT APPLE )
  set( CPACK_GENERATOR "DEB" )
  set( CPACK_PACKAGE_NAME "evvvolved" )
  set( CPACK_PACKAGE_VENDOR "Bro-Account" )
  set( CPACK_PACKAGE_CONTACT
       "Bro-Account <16629127+Bro-Account@users.noreply.github.com>" )
  set( CPACK_PACKAGE_DESCRIPTION_SUMMARY
       "Catalog the contents of removable volumes for offline browsing" )
  set( CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/Bro-Account/eVVVolved" )
  set( CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/COPYING" )
  # CPack ignores CMAKE_INSTALL_PREFIX inside packages and uses this prefix;
  # the DEB default (/usr) would scatter the program tree over /usr.
  set( CPACK_PACKAGING_INSTALL_PREFIX "/opt/evvvolved" )
  set( CPACK_DEBIAN_PACKAGE_NAME "evvvolved" )
  set( CPACK_DEBIAN_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}" )
  set( CPACK_DEBIAN_PACKAGE_SECTION "utils" )
  set( CPACK_DEBIAN_PACKAGE_PRIORITY "optional" )
  set( CPACK_DEBIAN_PACKAGE_HOMEPAGE "${CPACK_PACKAGE_HOMEPAGE_URL}" )
  set( CPACK_DEBIAN_FILE_NAME DEB-DEFAULT )
  set( CPACK_DEBIAN_PACKAGE_DEPENDS
       "libc6 (>= 2.39), libstdc++6 (>= 13), zlib1g, libwxgtk3.2-1 (>= 3.2.0)" )
endif()

include( CPack )
