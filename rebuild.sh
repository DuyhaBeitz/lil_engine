cmake -S . -B build -DPLATFORM=Desktop -DBACKEND=Advanced -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j$(nproc)

ln -sf "$(pwd)/assets" build/