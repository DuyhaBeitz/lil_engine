cmake -S . -B build-adv -DPLATFORM=Desktop -DBACKEND=Advanced -DCMAKE_BUILD_TYPE=Debug
cmake --build build-adv -j$(nproc)

ln -sf "$(pwd)/assets" build-adv/