# Cross-compiles for 32-bit Arm Linux (armhf, as on OSMC's Vero) with Ubuntu's arm-linux-gnueabihf
# toolchain and the armhf packages installed through multiarch.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER arm-linux-gnueabihf-g++)

# Libraries are found in the multiarch folders (/usr/lib/arm-linux-gnueabihf) before the host's.
set(CMAKE_LIBRARY_ARCHITECTURE arm-linux-gnueabihf)
