local project_name = "RISC_EMU"
local target_dir = "xmake-build"
local extension = ".bin"

set_project(project_name)
set_version("v0.2")
add_rules("plugin.compile_commands.autoupdate", {outputdir = ".vscode"})

add_rules("mode.debug")

local RISCV_Bin = "Rom_pro/os.bin"

-- define toolchain
toolchain("Complie")
    -- mark as standalone toolchain
    set_kind("standalone")
    -- set toolset
    set_toolset("cc", "g++")
    set_toolset("cxx", "g++")
    set_toolset("ld", "g++")

target(project_name)
    set_toolchains("Complie")
    set_kind("binary")
    set_targetdir(target_dir)
    set_objectdir(target_dir .. "/obj")
    set_dependir(target_dir .. "/dep")
    set_extension(extension)

    set_warnings("all")
    set_languages("c11", "cxx17")
    set_optimize("fastest")
    add_files("./src/**.cc")
    add_includedirs("./src")

on_run(function(target)
    os.exec("%s %s", target_dir.."/"..project_name..extension, RISCV_Bin)
end)

-- unit tests: link the emulator sources (minus main) with the test harness
target("RISC_EMU_TEST")
    set_toolchains("Complie")
    set_kind("binary")
    set_targetdir(target_dir)
    set_objectdir(target_dir .. "/obj_test")
    set_dependir(target_dir .. "/dep_test")

    set_warnings("all")
    set_languages("c11", "cxx17")
    set_optimize("fastest")
    add_files("./src/**.cc")
    remove_files("./src/main.cc")
    add_files("./tests/**.cc")
    add_includedirs("./src", "./tests")

    add_tests("isa")
