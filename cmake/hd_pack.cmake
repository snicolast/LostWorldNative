# The game's art (HD textures, HUD and text pictures, backdrops, the menus'
# pictures, music and sounds) is not kept in this repository: it is Nico
# TLW's folder of Nico HD Packs (https://github.com/snicolast/nicohdpacks,
# nicotlw/), published there as releases of its own (nicotlw-<commit>, with
# nicotlw.zip). It is downloaded at configure time from the release
# third_party/deps.txt fixes (its HDPack line; tools/pin_pack.py moves it, and
# hub.toml's), like NicoEngine. Its files are copied into the game's folder, where the game reads
# them: textures/, res/menu/, res/sound/, res/preview/.
#
# A file of the pack is copied when it is missing, or when the pack is a new
# one (another commit: textures/.hd_pack keeps which one was copied last).
# So a picture of the pack redrawn by hand with the same name stays until the
# pack changes, and pictures of your own with names of their own are never
# touched.
#
# To work on the art: -DHD_PACK_DIR=<a nicohdpacks checkout> copies from it
# instead, every file that differs, at each configure.
set(HD_PACK_DIR "" CACHE PATH "A nicohdpacks checkout to take the art from (empty: downloaded at the commit in third_party/deps.txt)")
file(TO_CMAKE_PATH "${HD_PACK_DIR}" HD_PACK_DIR)
set(stamp ${CMAKE_SOURCE_DIR}/textures/.hd_pack)
if(HD_PACK_DIR)
    set(pack_id "checkout ${HD_PACK_DIR}")
    set(pack ${HD_PACK_DIR}/nicotlw)
else()
    lw_dep(HDPack)
    # (the zip's one folder, nicotlw/, is unpacked as hd_pack's source; SOURCE_SUBDIR:
    # a folder with no CMakeLists.txt, so it is only unpacked)
    FetchContent_Declare(hd_pack
        URL ${HDPack_URL}
        URL_HASH ${HDPack_HASH}
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SOURCE_SUBDIR res)
    FetchContent_MakeAvailable(hd_pack)
    set(pack_id ${HDPack_HASH})
    set(pack ${hd_pack_SOURCE_DIR})
endif()
if(NOT EXISTS ${pack}/textures)
    message(FATAL_ERROR "No textures/ in the HD pack (${pack})")
endif()
set(last "")
if(EXISTS ${stamp})
    file(READ ${stamp} last)
    string(STRIP "${last}" last)
endif()
file(GLOB_RECURSE pack_files RELATIVE ${pack} ${pack}/*)
set(copied 0)
foreach(f IN LISTS pack_files)
    set(to ${CMAKE_SOURCE_DIR}/${f})
    if(HD_PACK_DIR OR NOT last STREQUAL pack_id OR NOT EXISTS ${to})
        # (COPYONLY: written only when it differs, folders made as needed)
        configure_file(${pack}/${f} ${to} COPYONLY)
        math(EXPR copied "${copied} + 1")
    endif()
endforeach()
if(NOT last STREQUAL pack_id)
    file(WRITE ${stamp} "${pack_id}\n")
endif()
list(LENGTH pack_files n)
message(STATUS "The HD pack: ${n} files from ${pack} (${copied} checked or copied)")
