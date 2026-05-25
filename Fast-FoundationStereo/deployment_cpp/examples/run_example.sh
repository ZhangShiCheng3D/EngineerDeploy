#!/bin/bash
# Example usage script

# Configuration
ENGINE_DIR="../engines"
OUTPUT_DIR="./output"

# Run inference
../build/ff_stereo_inference \
    --feature_engine "${ENGINE_DIR}/feature_runner.engine" \
    --post_engine "${ENGINE_DIR}/post_runner.engine" \
    --left left.png \
    --right right.png \
    --intrinsics intrinsics_example.txt \
    --output "${OUTPUT_DIR}" \
    --height 800 \
    --width 1280 \
    --warmup 5

echo "Results saved to ${OUTPUT_DIR}"
