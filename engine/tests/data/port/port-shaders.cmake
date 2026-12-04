# The shader tool of the test port, which the shader compiler runs on every stage of the SPIR-V code of a package, with the file of the code and the file to write after the script. It copies the SPIR-V code as the code of the port, where a real port writes the code that the shader compiler of its SDK makes from the SPIR-V or the HLSL of the stage.
file(COPY_FILE "${CMAKE_ARGV3}" "${CMAKE_ARGV4}")
