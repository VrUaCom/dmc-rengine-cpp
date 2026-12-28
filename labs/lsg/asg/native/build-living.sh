#!/bin/sh
# Builds the living body for the browser and packs the usual one. Needs zig (pip install ziglang==0.17.1) and node.
#   ZIG=path/to/zig asg/native/build-living.sh      writes asg/native/living.gz; half a minute goes into the packing
set -eu
cd "$(dirname "$0")/../.."
S=""
for f in living_genome bone_field bone_role bone_surface breath joint_skin living living_body skin_contact skin_layers muscle_fascia rib_cage living_deep living_small soft_skeleton bone_shape body_form skin_refine living_leg living_table; do S="$S src/$f.cpp"; done
O=$(mktemp -d)
"${ZIG:-zig}" c++ -target wasm32-wasi -mexec-model=reactor -std=c++23 -O3 -msimd128 -ffast-math -fno-finite-math-only -fno-exceptions -include asg/native/nothrow.hpp -Iinclude $S asg/native/living.cpp -s -o "$O/living.wasm"
node asg/native/pack.mjs "$O/living.wasm"
