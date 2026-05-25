/**
 * GWC (Group Wise Correlation) Volume CUDA Implementation
 * 
 * This module implements the group-wise correlation volume construction
 * used in Fast-FoundationStereo model.
 */

#include <cuda_runtime.h>
#include <cuda_fp16.h>
#include <math.h>

#define CUDA_CHECK(call) \
    do { \
        cudaError_t err = call; \
        if (err != cudaSuccess) { \
            printf("CUDA error at %s:%d: %s\n", __FILE__, __LINE__, \
                   cudaGetErrorString(err)); \
            return err; \
        } \
    } while(0)

// Template for float and half precision
template<typename T>
__device__ inline T normalize_value(T val, float norm_factor);

template<>
__device__ inline float normalize_value(float val, float norm_factor) {
    return val * norm_factor;
}

template<>
__device__ inline __half normalize_value(__half val, float norm_factor) {
    return __float2half(__half2float(val) * norm_factor);
}

/**
 * GWC Volume Kernel - Optimized implementation
 * 
 * For each pixel (h, w) in left image and each disparity d:
 *   volume[g, d, h, w] = sum over channels in group g of 
 *                        normalized(left_feat) * normalized(right_feat shifted by d)
 * 
 * @param left_feat: Left image features [B, C, H, W]
 * @param right_feat: Right image features [B, C, H, W]
 * @param volume: Output volume [B, G, D, H, W] where G is num_groups, D is max_disp/4
 * @param B: Batch size
 * @param C: Number of channels
 * @param H: Height
 * @param W: Width
 * @param D: Disparity range (max_disp // 4)
 * @param G: Number of groups
 * @param normalize: Whether to normalize features
 */
template<typename T>
__global__ void gwc_volume_kernel(
    const T* __restrict__ left_feat,
    const T* __restrict__ right_feat,
    T* __restrict__ volume,
    int B, int C, int H, int W, int D, int G,
    bool normalize)
{
    // Each thread computes one element: volume[b, g, d, h, w]
    int tid = blockIdx.x * blockDim.x + threadIdx.x;
    int total_elements = B * G * D * H * W;
    
    if (tid >= total_elements) return;
    
    // Decode indices
    int tmp = tid;
    int w = tmp % W; tmp /= W;
    int h = tmp % H; tmp /= H;
    int d = tmp % D; tmp /= D;
    int g = tmp % G; tmp /= G;
    int b = tmp;
    
    int channels_per_group = C / G;
    
    // Compute group-wise correlation
    float corr_sum = 0.0f;
    float left_norm_sq = 0.0f;
    float right_norm_sq = 0.0f;
    
    #pragma unroll
    for (int c_offset = 0; c_offset < channels_per_group; ++c_offset) {
        int c = g * channels_per_group + c_offset;
        
        // Left feature index: [b, c, h, w]
        int left_idx = ((b * C + c) * H + h) * W + w;
        float left_val = (sizeof(T) == 2) ? __half2float(left_feat[left_idx]) : left_feat[left_idx];
        
        // Right feature index: [b, c, h, w - d] (shifted by disparity)
        int w_right = w - d;
        float right_val = 0.0f;
        if (w_right >= 0) {
            int right_idx = ((b * C + c) * H + h) * W + w_right;
            right_val = (sizeof(T) == 2) ? __half2float(right_feat[right_idx]) : right_feat[right_idx];
        }
        
        if (normalize) {
            left_norm_sq += left_val * left_val;
            right_norm_sq += right_val * right_val;
        }
        corr_sum += left_val * right_val;
    }
    
    // Apply normalization
    if (normalize) {
        float norm_factor = sqrtf(left_norm_sq) * sqrtf(right_norm_sq) + 1e-8f;
        corr_sum /= norm_factor;
    }
    
    // Store result: volume[b, g, d, h, w]
    int vol_idx = ((((b * G + g) * D + d) * H + h) * W + w);
    if (sizeof(T) == 2) {
        volume[vol_idx] = __float2half(corr_sum);
    } else {
        volume[vol_idx] = corr_sum;
    }
}

/**
 * Optimized GWC Volume Kernel with shared memory
 * Uses shared memory for better memory access patterns
 */
template<typename T, int BLOCK_SIZE=256>
__global__ void gwc_volume_kernel_shared(
    const T* __restrict__ left_feat,
    const T* __restrict__ right_feat,
    T* __restrict__ volume,
    int B, int C, int H, int W, int D, int G,
    bool normalize)
{
    __shared__ float s_left[BLOCK_SIZE];
    __shared__ float s_right[BLOCK_SIZE];
    
    int tid = blockIdx.x * blockDim.x + threadIdx.x;
    int total_elements = B * G * D * H * W;
    
    if (tid >= total_elements) return;
    
    // Decode indices
    int tmp = tid;
    int w = tmp % W; tmp /= W;
    int h = tmp % H; tmp /= H;
    int d = tmp % D; tmp /= D;
    int g = tmp % G; tmp /= G;
    int b = tmp;
    
    int channels_per_group = C / G;
    float corr_sum = 0.0f;
    float left_norm_sq = 0.0f;
    float right_norm_sq = 0.0f;
    
    for (int c_offset = 0; c_offset < channels_per_group; ++c_offset) {
        int c = g * channels_per_group + c_offset;
        
        // Load left feature
        int left_idx = ((b * C + c) * H + h) * W + w;
        float left_val = (sizeof(T) == 2) ? __half2float(left_feat[left_idx]) : left_feat[left_idx];
        
        // Load right feature with disparity shift
        int w_right = w - d;
        float right_val = 0.0f;
        if (w_right >= 0) {
            int right_idx = ((b * C + c) * H + h) * W + w_right;
            right_val = (sizeof(T) == 2) ? __half2float(right_feat[right_idx]) : right_feat[right_idx];
        }
        
        s_left[threadIdx.x] = left_val;
        s_right[threadIdx.x] = right_val;
        __syncthreads();
        
        if (normalize) {
            left_norm_sq += left_val * left_val;
            right_norm_sq += right_val * right_val;
        }
        corr_sum += left_val * right_val;
        
        __syncthreads();
    }
    
    if (normalize) {
        float norm_factor = sqrtf(left_norm_sq) * sqrtf(right_norm_sq) + 1e-8f;
        corr_sum /= norm_factor;
    }
    
    int vol_idx = ((((b * G + g) * D + d) * H + h) * W + w);
    if (sizeof(T) == 2) {
        volume[vol_idx] = __float2half(corr_sum);
    } else {
        volume[vol_idx] = corr_sum;
    }
}

// C++ wrapper functions
extern "C" {

/**
 * Build GWC Volume - Float32 version
 */
cudaError_t buildGWCVolumeFloat32(
    const float* d_left_feat,
    const float* d_right_feat,
    float* d_volume,
    int B, int C, int H, int W, int D, int G,
    bool normalize,
    cudaStream_t stream)
{
    int total_elements = B * G * D * H * W;
    const int block_size = 256;
    const int num_blocks = (total_elements + block_size - 1) / block_size;
    
    gwc_volume_kernel<float><<<num_blocks, block_size, 0, stream>>>(
        d_left_feat, d_right_feat, d_volume,
        B, C, H, W, D, G, normalize);
    
    return cudaGetLastError();
}

/**
 * Build GWC Volume - Float16 version
 */
cudaError_t buildGWCVolumeFloat16(
    const __half* d_left_feat,
    const __half* d_right_feat,
    __half* d_volume,
    int B, int C, int H, int W, int D, int G,
    bool normalize,
    cudaStream_t stream)
{
    int total_elements = B * G * D * H * W;
    const int block_size = 256;
    const int num_blocks = (total_elements + block_size - 1) / block_size;
    
    gwc_volume_kernel<__half><<<num_blocks, block_size, 0, stream>>>(
        d_left_feat, d_right_feat, d_volume,
        B, C, H, W, D, G, normalize);
    
    return cudaGetLastError();
}

/**
 * Build GWC Volume - Generic wrapper that selects precision
 */
cudaError_t buildGWCVolume(
    const void* d_left_feat,
    const void* d_right_feat,
    void* d_volume,
    int B, int C, int H, int W, int D, int G,
    bool normalize,
    bool use_fp16,
    cudaStream_t stream)
{
    if (use_fp16) {
        return buildGWCVolumeFloat16(
            static_cast<const __half*>(d_left_feat),
            static_cast<const __half*>(d_right_feat),
            static_cast<__half*>(d_volume),
            B, C, H, W, D, G, normalize, stream);
    } else {
        return buildGWCVolumeFloat32(
            static_cast<const float*>(d_left_feat),
            static_cast<const float*>(d_right_feat),
            static_cast<float*>(d_volume),
            B, C, H, W, D, G, normalize, stream);
    }
}

// FP32 → FP16 conversion kernel
__global__ void convert_f32_to_f16_kernel(const float* src, __half* dst, int n) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < n) dst[i] = __float2half(src[i]);
}

cudaError_t convertFP32toFP16GPU(const float* d_src, __half* d_dst, int n, cudaStream_t stream) {
    const int block = 256;
    const int grid = (n + block - 1) / block;
    convert_f32_to_f16_kernel<<<grid, block, 0, stream>>>(d_src, d_dst, n);
    return cudaGetLastError();
}

} // extern "C"
