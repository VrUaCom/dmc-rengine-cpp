#!/bin/sh
# Builds the living body for the browser and packs the usual one. Needs zig (pip install ziglang==0.17.1) and node.
#   ZIG=path/to/zig asg/native/build-living.sh      writes asg/native/living.gz; half a minute goes into the packing
set -eu
cd "$(dirname "$0")/../.."
O=$(mktemp -d)
export O ZIG="${ZIG:-zig}"
FLAGS="-target wasm32-wasi -mexec-model=reactor -std=c++23 -O3 -msimd128 -ffast-math -fno-finite-math-only -fno-exceptions"
export FLAGS
S="asg/native/living.cpp"
for f in living_genome bone_field bone_role bone_surface breath joint_skin living living_body skin_contact skin_layers muscle_fascia rib_cage living_deep living_small soft_skeleton bone_shape bone_sizes body_form face_form muscle_root sinew balance mould skin_refine living_leg living_table; do S="$S src/$f.cpp"; done
printf '%s\n' $S | xargs -P4 -I{} sh -c '"$ZIG" c++ $FLAGS -include asg/native/nothrow.hpp -Iinclude -c {} -o "$O/$(echo {} | tr / _).o"'
"$ZIG" c++ $FLAGS $(for f in $S; do echo "$O/$(echo $f | tr / _).o"; done) -s -o "$O/living.wasm"
node asg/native/pack.mjs "$O/living.wasm"
