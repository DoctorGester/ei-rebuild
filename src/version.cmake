# The build's version written as a C header (CMakeLists.txt runs it in every build; the header changes only when the
# version does). It is the release's git tag, never written down in the source:
#   the Release workflow names the version it is making (the environment's EI_VERSION, "v1.2.3");
#   a checkout asks git: the last tag, the commits since and the commit ("v1.2.3-5-gabcdef012");
#   a source archive from GitHub carries the same line (src/version_archive.txt, filled in by git archive);
#   else 0.0.0. A checkout without its tags has 0.0.0 and the commit.
# cmake -DSOURCE_DIR=<repository> -DOUT=<header> -P version.cmake
set(version "$ENV{EI_VERSION}")
if(NOT version)
    find_package(Git QUIET)
    if(GIT_FOUND AND EXISTS "${SOURCE_DIR}/.git")
        execute_process(COMMAND ${GIT_EXECUTABLE} describe --tags --match "v[0-9]*" --always
            WORKING_DIRECTORY ${SOURCE_DIR} OUTPUT_VARIABLE version OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    endif()
endif()
if(NOT version)
    file(STRINGS "${SOURCE_DIR}/src/version_archive.txt" version LIMIT_COUNT 1)
endif()
if(version MATCHES "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)(.*)$")
    set(numbers "${CMAKE_MATCH_1},${CMAKE_MATCH_2},${CMAKE_MATCH_3}")
    set(rest "${CMAKE_MATCH_4}")
    string(SUBSTRING "${version}" 1 -1 text)
    # The commits since the tag as the fourth number.
    set(commits 0)
    if(rest MATCHES "-([0-9]+)-g[0-9a-f]+$")
        set(commits ${CMAKE_MATCH_1})
    endif()
    set(numbers "${numbers},${commits}")
else()
    set(numbers "0,0,0,0")
    set(text "0.0.0")
    if(version MATCHES "^[0-9a-f]+$")
        set(text "0.0.0-g${version}")
    endif()
endif()
file(CONFIGURE OUTPUT ${OUT} CONTENT "// Written by src/version.cmake.
#define EI_VERSION_NUMBER ${numbers}
#define EI_VERSION_TEXT \"${text}\"
")
