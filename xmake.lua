set_project("genicam")
set_version("0.0.1")
set_xmakever("2.7.0")

-- Set C++ standard
set_languages("c++20")

-- Add build options
add_rules("mode.debug", "mode.release")

-- Compiler warnings and flags
add_cxxflags("-Wall", "-Wextra", "-Wpedantic")
add_cxxflags("-Wno-reorder", "-Wno-narrowing", "-Wno-array-bounds")
add_cxxflags("-Wno-unused-variable", "-Wno-unused-parameter", "-Wno-stringop-overflow", "-Wno-unused-but-set-variable")

-- Add global search paths for packages in ~/.local
local home = os.getenv("HOME")
if home then
    add_includedirs(path.join(home, ".local/include"))
    add_linkdirs(path.join(home, ".local/lib"))
end

-- Add devbox/nix paths for system packages
local cmake_prefix = os.getenv("CMAKE_PREFIX_PATH")
if cmake_prefix then
    local include_dir = path.join(cmake_prefix, "include")
    local lib_dir = path.join(cmake_prefix, "lib")
    if os.isdir(include_dir) then
        add_includedirs(include_dir)
    end
    if os.isdir(lib_dir) then
        add_linkdirs(lib_dir)
    end
end

local pkg_config = os.getenv("PKG_CONFIG_PATH")
if pkg_config then
    -- Split PKG_CONFIG_PATH by ':' and process each path
    for _, pkgconfig_path in ipairs(pkg_config:split(':')) do
        if os.isdir(pkgconfig_path) then
            -- PKG_CONFIG_PATH typically points to .../lib/pkgconfig
            -- We want to get the prefix (two levels up) to find include and lib
            local lib_dir = path.directory(pkgconfig_path)  -- .../lib
            local prefix_dir = path.directory(lib_dir)      -- .../
            local include_dir = path.join(prefix_dir, "include")

            if os.isdir(lib_dir) then
                add_linkdirs(lib_dir)
            end
            if os.isdir(include_dir) then
                add_includedirs(include_dir)
            end
        end
    end
end

-- Options
option("examples")
    set_default(false)
    set_showmenu(true)
    set_description("Build examples")
option_end()

option("tests")
    set_default(false)
    set_showmenu(true)
    set_description("Enable tests")
option_end()

-- GenICam SDK configuration
local GENICAM_VERSION = "2025.10"
local GENICAM_SDK_VERSION = "V3_5_0"
local GENICAM_XTRA_DIR = path.join(os.projectdir(), "xtra")
local GENICAM_PKG_DIR = path.join(GENICAM_XTRA_DIR, "GenICam_Package_" .. GENICAM_VERSION)
local GENICAM_SDK_DIR = path.join(GENICAM_XTRA_DIR, "genicam_sdk")

-- GenICam SDK package (download from EMVA)
-- This package downloads the official GenICam SDK and extracts it

package("genicam_sdk")
    set_homepage("https://www.emva.org/standards-technology/genicam/")
    set_description("GenICam SDK from EMVA")

    on_fetch(function (package)
        import("net.http")
        import("utils.archive")

        local zip_file = path.join(GENICAM_XTRA_DIR, "GenICam_Package_" .. GENICAM_VERSION .. ".zip")

        -- Create xtra directory if not exists
        if not os.isdir(GENICAM_XTRA_DIR) then
            os.mkdir(GENICAM_XTRA_DIR)
        end

        -- Download main package zip if not exists
        if not os.isfile(zip_file) then
            print("Downloading GenICam SDK package...")
            http.download("https://www.emva.org/wp-content/uploads/GenICam_Package_" .. GENICAM_VERSION .. ".zip", zip_file)
        end

        -- Extract main package if not already extracted
        if not os.isdir(GENICAM_PKG_DIR) then
            print("Extracting GenICam package...")
            archive.extract(zip_file, GENICAM_XTRA_DIR)
        end

        -- Determine platform-specific SDK and Runtime archives
        local sdk_archive, runtime_archive
        if is_plat("linux") then
            if is_arch("x86_64", "x64") then
                sdk_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Linux64_x64_gcc48-SDK.tar.gz"
                runtime_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Linux64_x64_gcc48-Runtime.tar.gz"
            elseif is_arch("arm64", "aarch64") then
                sdk_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Linux64_ARM_gcc49-SDK.tar.gz"
                runtime_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Linux64_ARM_gcc49-Runtime.tar.gz"
            end
        elseif is_plat("macosx") then
            sdk_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Mac64_Universal_clang140-SDK.tar.gz"
            runtime_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Mac64_Universal_clang140-Runtime.tar.gz"
        elseif is_plat("windows") then
            if is_arch("x64", "x86_64") then
                sdk_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Win64_x64_VC141-Release-SDK.zip"
                runtime_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Win64_x64_VC141-Release-Runtime.zip"
            else
                sdk_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Win32_i86_VC141-Release-SDK.zip"
                runtime_archive = "GenICam_" .. GENICAM_SDK_VERSION .. "-Win32_i86_VC141-Release-Runtime.zip"
            end
        end

        if not sdk_archive then
            print("Warning: No GenICam SDK available for current platform/arch")
            return
        end

        local ref_impl_dir = path.join(GENICAM_PKG_DIR, "Reference Implementation")

        -- Extract SDK if not already extracted
        if not os.isdir(GENICAM_SDK_DIR) then
            os.mkdir(GENICAM_SDK_DIR)
            
            local sdk_path = path.join(ref_impl_dir, sdk_archive)
            if os.isfile(sdk_path) then
                print("Extracting GenICam SDK headers...")
                archive.extract(sdk_path, GENICAM_SDK_DIR)
            end

            local runtime_path = path.join(ref_impl_dir, runtime_archive)
            if os.isfile(runtime_path) then
                print("Extracting GenICam Runtime libraries...")
                archive.extract(runtime_path, GENICAM_SDK_DIR)
            end
        end

        print("GenICam SDK ready at: " .. GENICAM_SDK_DIR)
    end)

    on_install(function (package)
        -- Copy headers and libraries to package install directory
        local include_dir = path.join(GENICAM_SDK_DIR, "library", "CPP", "include")
        local c_include_dir = path.join(GENICAM_SDK_DIR, "library", "C", "include")
        
        if os.isdir(include_dir) then
            os.cp(path.join(include_dir, "*"), path.join(package:installdir(), "include"))
        end
        if os.isdir(c_include_dir) then
            os.cp(path.join(c_include_dir, "*"), path.join(package:installdir(), "include"))
        end

        -- Copy libraries
        local bin_dir
        if is_plat("linux") then
            if is_arch("x86_64", "x64") then
                bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Linux64_x64")
            elseif is_arch("arm64", "aarch64") then
                bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Linux64_ARM")
            end
        elseif is_plat("macosx") then
            bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Mac64_Universal")
        elseif is_plat("windows") then
            if is_arch("x64", "x86_64") then
                bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Win64_x64")
            else
                bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Win32_i86")
            end
        end

        if bin_dir and os.isdir(bin_dir) then
            os.cp(path.join(bin_dir, "*"), path.join(package:installdir(), "lib"))
        end
    end)

    on_load(function (package)
        -- Set include directories
        local include_dir = path.join(GENICAM_SDK_DIR, "library", "CPP", "include")
        local c_include_dir = path.join(GENICAM_SDK_DIR, "library", "C", "include")
        
        if os.isdir(include_dir) then
            package:add("includedirs", include_dir)
        end
        if os.isdir(c_include_dir) then
            package:add("includedirs", c_include_dir)
        end

        -- Add GenTL, GenDC, PFNC headers from the package
        local gentl_dir = path.join(GENICAM_PKG_DIR, "GenTL")
        local gendc_dir = path.join(GENICAM_PKG_DIR, "GenDC")
        local sfnc_dir = path.join(GENICAM_PKG_DIR, "SFNC")
        
        if os.isdir(gentl_dir) then
            package:add("includedirs", gentl_dir)
        end
        if os.isdir(gendc_dir) then
            package:add("includedirs", gendc_dir)
        end
        if os.isdir(sfnc_dir) then
            package:add("includedirs", sfnc_dir)
        end

        -- Set library directories and links
        local bin_dir
        if is_plat("linux") then
            if is_arch("x86_64", "x64") then
                bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Linux64_x64")
            elseif is_arch("arm64", "aarch64") then
                bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Linux64_ARM")
            end
        elseif is_plat("macosx") then
            bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Mac64_Universal")
        elseif is_plat("windows") then
            if is_arch("x64", "x86_64") then
                bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Win64_x64")
            else
                bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Win32_i86")
            end
        end

        if bin_dir and os.isdir(bin_dir) then
            package:add("linkdirs", bin_dir)
            -- Add main GenICam libraries
            package:add("links", "GenApi_gcc48_v3_5", "GCBase_gcc48_v3_5", "Log_gcc48_v3_5", 
                        "MathParser_gcc48_v3_5", "XmlParser_gcc48_v3_5", "NodeMapData_gcc48_v3_5")
        end
    end)
package_end()



-- Add required packages
add_requires("genicam_sdk")

if has_config("tests") then
    add_requires("doctest")
end

-- Add GenICam SDK include directories globally (after package fetch ensures dirs exist)
-- These are added globally so all targets can access the GenICam headers
if os.isdir(GENICAM_SDK_DIR) then
    local cpp_include = path.join(GENICAM_SDK_DIR, "library", "CPP", "include")
    local c_include = path.join(GENICAM_SDK_DIR, "library", "C", "include")
    local gentl_include = path.join(GENICAM_PKG_DIR, "GenTL")
    local gendc_include = path.join(GENICAM_PKG_DIR, "GenDC")
    local sfnc_include = path.join(GENICAM_PKG_DIR, "SFNC")
    
    if os.isdir(cpp_include) then add_includedirs(cpp_include) end
    if os.isdir(c_include) then add_includedirs(c_include) end
    if os.isdir(gentl_include) then add_includedirs(gentl_include) end
    if os.isdir(gendc_include) then add_includedirs(gendc_include) end
    if os.isdir(sfnc_include) then add_includedirs(sfnc_include) end
    
    -- Add library directory
    local bin_dir = path.join(GENICAM_SDK_DIR, "bin", "Linux64_x64")
    if os.isdir(bin_dir) then
        add_linkdirs(bin_dir)
    end
end

-- Main library target
target("genicam")
    set_kind("static")
    -- Add source files
    add_files("src/genicam/*.cpp")
    -- Add header files
    add_headerfiles("include/(genicam/**.hpp)")
    add_includedirs("include", {public = true})
    -- Link GenICam SDK (public so dependents get the includes/links)
    add_packages("genicam_sdk", {public = true})

    -- Set install files
    add_installfiles("include/(genicam/**.hpp)")
    on_install(function (target)
        local installdir = target:installdir()
        os.cp(target:targetfile(), path.join(installdir, "lib", path.filename(target:targetfile())))
    end)
target_end()

-- Examples (only build when genicam is the main project)
if has_config("examples") and os.projectdir() == os.curdir() then
    for _, filepath in ipairs(os.files("examples/*.cpp")) do
        local filename = path.basename(filepath)
        target(filename)
            set_kind("binary")
            add_files(filepath)
            add_deps("genicam")
            add_includedirs("include")
            -- Add Aravis/glib using pkg-config at load time
            on_load(function (target)
                -- Get glib paths
                local glib_includedir = os.iorun("pkg-config --variable=includedir glib-2.0"):trim()
                local glib_libdir = os.iorun("pkg-config --variable=libdir glib-2.0"):trim()
                local aravis_includedir = os.iorun("pkg-config --variable=includedir aravis-0.8"):trim()
                local aravis_libdir = os.iorun("pkg-config --variable=libdir aravis-0.8"):trim()
                
                if glib_includedir and #glib_includedir > 0 then
                    target:add("includedirs", glib_includedir)
                    target:add("includedirs", path.join(glib_includedir, "glib-2.0"))
                    target:add("includedirs", path.join(glib_libdir, "glib-2.0/include"))
                end
                if glib_libdir and #glib_libdir > 0 then
                    target:add("linkdirs", glib_libdir)
                end
                if aravis_includedir and #aravis_includedir > 0 then
                    target:add("includedirs", aravis_includedir)
                    target:add("includedirs", path.join(aravis_includedir, "aravis-0.8"))
                end
                if aravis_libdir and #aravis_libdir > 0 then
                    target:add("linkdirs", aravis_libdir)
                end
                
                target:add("links", "aravis-0.8", "gio-2.0", "gobject-2.0", "glib-2.0")
                target:add("cxflags", "-pthread")
                target:add("ldflags", "-pthread")
            end)
        target_end()
    end
end

-- Tests (only build when genicam is the main project)
if has_config("tests") and os.projectdir() == os.curdir() then
    for _, filepath in ipairs(os.files("test/*.cpp")) do
        local filename = path.basename(filepath)
        target(filename)
            set_kind("binary")
            add_files(filepath)
            add_deps("genicam")
            add_packages("genicam_sdk", "doctest")
            add_includedirs("include")
            add_defines("DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN")
            -- Add as test
            add_tests("default", {rundir = os.projectdir()})
        target_end()
    end
end

-- Task to generate CMakeLists.txt
task("cmake")
    on_run(function ()
        import("core.project.config")

        -- Load configuration
        config.load()

        -- Generate CMakeLists.txt
        os.exec("xmake project -k cmakelists")

        print("CMakeLists.txt generated successfully!")
    end)

    set_menu {
        usage = "xmake cmake",
        description = "Generate CMakeLists.txt from xmake.lua",
        options = {}
    }
task_end()
