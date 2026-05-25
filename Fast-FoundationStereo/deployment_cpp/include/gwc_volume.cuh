/**
 * GWC Volume CUDA Header
 * 
 * C++ interface for group-wise correlation volume construction
 */

#pragma once

#include <cuda_runtime.h>
#include <cuda_fp16.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Build GWC Volume - Generic wrapper
 * 
 * @param d_left_feat: Device pointer to left features [B, C, H, W]
 * @param d_right_feat: Device pointer to right features [B, C, H, W]
 * @param d_volume: Device pointer to output volume [B, G, D, H, W]
 * @param B: Batch size
 * @param C: Number of channels
 * @param H: Height
 * @param W: Width
 * @param D: Disparity range (max_disp // 4)
 * @param G: Number of groups
 * @param normalize: Whether to L2-normalize features before correlation
 * @param use_fp16: Whether to use FP16 precision
 * @param stream: CUDA stream
 * @return: cudaError_t status
 */
cudaError_t buildGWCVolume(
    const void* d_left_feat,
    const void* d_right_feat,
    void* d_volume,
    int B, int C, int H, int W, int D, int G,
    bool normalize,
    bool use_fp16,
    cudaStream_t stream = 0);

/**
 * Float32 specific version
 */
cudaError_t buildGWCVolumeFloat32(
    const float* d_left_feat,
    const float* d_right_feat,
    float* d_volume,
    int B, int C, int H, int W, int D, int G,
    bool normalize,
    cudaStream_t stream = 0);

/**
 * Float16 specific version
 */
cudaError_t buildGWCVolumeFloat16(
    const __half* d_left_feat,
    const __half* d_right_feat,
    __half* d_volume,
    int B, int C, int H, int W, int D, int G,
    bool normalize,
    cudaStream_t stream = 0);

/**
 * Convert FP32 array to FP16 on GPU
 */
cudaError_t convertFP32toFP16GPU(
    const float* d_src,
    __half* d_dst,
    int num_elements,
    cudaStream_t stream = 0);

#ifdef __cplusplus
}
#endif
