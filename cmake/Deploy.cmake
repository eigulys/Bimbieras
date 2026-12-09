# Deploy: Release DLL lands in build/dist; `install-fl` copies it into FL Studio.
# Writing into "C:\Program Files\Image-Line\..." may require an elevated shell.

set(FL_PLUGIN_DIR "C:/Program Files/Image-Line/FL Studio 2026/Plugins/Fruity/Generators/Bimbieras"
    CACHE PATH "FL Studio plugin deploy directory (Generators, not Effects)")

set_target_properties(Bimbieras PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/dist"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG   "${CMAKE_BINARY_DIR}/Debug")

file(WRITE "${CMAKE_BINARY_DIR}/Plugin.nfo" "ps_vendorname=Bimbieras\n")

add_custom_target(install-fl
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${FL_PLUGIN_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "$<TARGET_FILE:Bimbieras>" "${FL_PLUGIN_DIR}/Bimbieras_x64.dll"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_BINARY_DIR}/Plugin.nfo" "${FL_PLUGIN_DIR}/Plugin.nfo"
    DEPENDS Bimbieras
    COMMENT "Installing Bimbieras_x64.dll + Plugin.nfo into ${FL_PLUGIN_DIR}")