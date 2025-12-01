# Build Instructions for DF Co-Op

## Requirements
*   **CMake** (3.10 or newer)
*   **Visual Studio 2022** (with C++ Desktop Development workload)
*   **Git** (for cloning submodules)

## Prerequisites
Ensure you have cloned the repository and its submodules:
```bash
cd dfcoop
git submodule update --init --recursive
```

## Building
1.  Create a build directory:
    ```bash
    mkdir build
    cd build
    ```

2.  Configure the project (Windows):
    ```bash
    cmake .. -G "Visual Studio 17 2022" -A x64
    ```

3.  Build the plugin:
    ```bash
    cmake --build . --config Release
    ```

    *Note: The first build will take some time as it compiles the DFHack library and generates the necessary DF header files (`df/world.h`, etc.).*

## Installation
After a successful build, the plugin DLL will be located in:
`build/plugin/Release/coopserver.plug.dll`

Copy this file to your Dwarf Fortress plugins directory:
`Dwarf Fortress/hack/plugins/coopserver.plug.dll`
