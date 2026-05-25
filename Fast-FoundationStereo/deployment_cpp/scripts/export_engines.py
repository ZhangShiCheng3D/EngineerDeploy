#!/usr/bin/env python3
"""
Export Fast-FoundationStereo to TensorRT engines for C++ deployment

This script exports the PyTorch model to two TensorRT engines:
1. feature_runner.engine - Feature extraction network
2. post_runner.engine - Cost aggregation and refinement network

Usage:
    python export_engines.py \
        --model_path weights/model_best_bp2_serialize.pth \
        --output_dir ./engines \
        --height 800 \
        --width 1280 \
        --max_disp 192 \
        --valid_iters 8
"""

import argparse
import os
import sys
import warnings
import logging

# Suppress warnings
warnings.filterwarnings("ignore")
os.environ["TORCH_COMPILE_DISABLE"] = "1"
os.environ["TORCHDYNAMO_DISABLE"] = "1"

import torch
import yaml

# Add parent directory to path
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', '..'))

from core.foundation_stereo import FastFoundationStereo, TrtFeatureRunner, TrtPostRunner
import Utils as U


def parse_args():
    parser = argparse.ArgumentParser(description='Export Fast-FoundationStereo to TensorRT')
    parser.add_argument('--model_path', type=str, required=True,
                        help='Path to model_best_bp2_serialize.pth')
    parser.add_argument('--output_dir', type=str, default='./engines',
                        help='Directory to save engines')
    parser.add_argument('--height', type=int, default=800,
                        help='Input image height (must be divisible by 32)')
    parser.add_argument('--width', type=int, default=1280,
                        help='Input image width (must be divisible by 32)')
    parser.add_argument('--max_disp', type=int, default=192,
                        help='Maximum disparity')
    parser.add_argument('--valid_iters', type=int, default=8,
                        help='Number of refinement iterations')
    parser.add_argument('--fp16', action='store_true', default=True,
                        help='Use FP16 precision')
    parser.add_argument('--no-fp16', action='store_true',
                        help='Disable FP16 precision')
    parser.add_argument('--cv_group', type=int, default=8,
                        help='Number of groups for GWC')
    return parser.parse_args()


def export_onnx(args, model, output_dir):
    """Export model to ONNX format"""
    os.makedirs(output_dir, exist_ok=True)
    
    device = torch.device('cuda' if torch.cuda.is_available() else 'cpu')
    model = model.to(device).eval()
    
    # Create runners
    feature_runner = TrtFeatureRunner(model).to(device).eval()
    post_runner = TrtPostRunner(model).to(device).eval()
    
    # Create dummy inputs
    dummy_input = torch.randn(1, 3, args.height, args.width, device=device) * 255.0
    
    # Export feature runner
    feature_onnx_path = os.path.join(output_dir, 'feature_runner.onnx')
    print(f"Exporting feature_runner to {feature_onnx_path}...")
    
    with torch.no_grad():
        torch.onnx.export(
            feature_runner,
            (dummy_input, dummy_input.clone()),
            feature_onnx_path,
            opset_version=17,
            input_names=['left', 'right'],
            output_names=['features_left_04', 'features_left_08', 
                          'features_left_16', 'features_left_32',
                          'features_right_04', 'stem_2x'],
            do_constant_folding=True,
            dynamo=False,
        )
    
    # Get feature dimensions for GWC volume
    with torch.no_grad():
        outputs = feature_runner(dummy_input, dummy_input.clone())
        feat_04 = outputs[0]  # features_left_04
        B, C, H4, W4 = feat_04.shape
        D = args.max_disp // 4
        
        # Create dummy GWC volume
        gwc_volume = torch.randn(B, args.cv_group, D, H4, W4, device=device, dtype=torch.float16)
    
    # Export post runner
    post_onnx_path = os.path.join(output_dir, 'post_runner.onnx')
    print(f"Exporting post_runner to {post_onnx_path}...")
    
    with torch.no_grad():
        torch.onnx.export(
            post_runner,
            (outputs[0].float(), outputs[1].float(), outputs[2].float(), outputs[3].float(),
             outputs[4].float(), outputs[5].float(), gwc_volume.float()),
            post_onnx_path,
            opset_version=17,
            input_names=['features_left_04', 'features_left_08',
                        'features_left_16', 'features_left_32',
                        'features_right_04', 'stem_2x', 'gwc_volume'],
            output_names=['disp'],
            do_constant_folding=True,
            dynamo=False,
        )
    
    # Save configuration
    config = {
        'input_height': args.height,
        'input_width': args.width,
        'max_disp': args.max_disp,
        'disp_range': D,
        'valid_iters': args.valid_iters,
        'cv_group': args.cv_group,
        'use_fp16': args.fp16 and not args.no_fp16,
        'feature_channels': C,
        'feature_height': H4,
        'feature_width': W4,
    }
    
    config_path = os.path.join(output_dir, 'config.yaml')
    with open(config_path, 'w') as f:
        yaml.dump(config, f)
    print(f"Saved configuration to {config_path}")
    
    return feature_onnx_path, post_onnx_path, config


def convert_onnx_to_trt(onnx_path, engine_path, fp16=True, workspace_mb=4096):
    """Convert ONNX to TensorRT engine using trtexec or Python API"""
    
    # Try using trtexec first
    import shutil
    trtexec = shutil.which('trtexec')
    
    if trtexec:
        print(f"Using trtexec to convert {os.path.basename(onnx_path)}...")
        cmd = [
            trtexec,
            f'--onnx={onnx_path}',
            f'--saveEngine={engine_path}',
            f'--workspace={workspace_mb}',
            '--useCudaGraph',
        ]
        if fp16:
            cmd.append('--fp16')
        
        import subprocess
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode != 0:
            print(f"trtexec failed: {result.stderr}")
            return False
        return True
    
    # Fallback to TensorRT Python API
    try:
        import tensorrt as trt
        print(f"Using TensorRT Python API to convert {os.path.basename(onnx_path)}...")
        
        logger = trt.Logger(trt.Logger.WARNING)
        builder = trt.Builder(logger)
        network = builder.create_network(
            1 << int(trt.NetworkDefinitionCreationFlag.EXPLICIT_BATCH)
        )
        parser = trt.OnnxParser(network, logger)
        
        with open(onnx_path, 'rb') as f:
            if not parser.parse(f.read()):
                for error in range(parser.num_errors):
                    print(parser.get_error(error))
                return False
        
        config = builder.create_builder_config()
        config.max_workspace_size = workspace_mb * (1 << 20)
        if fp16:
            config.set_flag(trt.BuilderFlag.FP16)
        
        # Build engine
        serialized_engine = builder.build_serialized_network(network, config)
        if serialized_engine is None:
            print("Failed to build engine")
            return False
        
        with open(engine_path, 'wb') as f:
            f.write(serialized_engine)
        
        return True
        
    except ImportError:
        print("TensorRT Python API not available. Please install TensorRT or ensure trtexec is in PATH.")
        return False


def main():
    args = parse_args()
    U.set_logging_format()
    
    # Disable gradient computation
    torch.autograd.set_grad_enabled(False)
    
    print("=" * 60)
    print("Fast-FoundationStereo TensorRT Engine Export")
    print("=" * 60)
    print()
    
    # Validate input size
    if args.height % 32 != 0 or args.width % 32 != 0:
        print(f"Error: height ({args.height}) and width ({args.width}) must be divisible by 32")
        return 1
    
    # Load model
    print(f"Loading model from {args.model_path}...")
    if not os.path.exists(args.model_path):
        print(f"Error: Model file not found: {args.model_path}")
        return 1
    
    model = torch.load(args.model_path, map_location='cpu', weights_only=False)
    model.args.max_disp = args.max_disp
    model.args.valid_iters = args.valid_iters
    model.eval()
    
    print(f"Model loaded successfully")
    print(f"  Input size: {args.height}x{args.width}")
    print(f"  Max disparity: {args.max_disp}")
    print(f"  FP16: {args.fp16 and not args.no_fp16}")
    print()
    
    # Export ONNX
    print("Step 1/2: Exporting ONNX models...")
    feature_onnx, post_onnx, config = export_onnx(args, model, args.output_dir)
    print()
    
    # Convert to TensorRT
    print("Step 2/2: Converting ONNX to TensorRT engines...")
    
    feature_engine = os.path.join(args.output_dir, 'feature_runner.engine')
    post_engine = os.path.join(args.output_dir, 'post_runner.engine')
    
    use_fp16 = args.fp16 and not args.no_fp16
    
    if not convert_onnx_to_trt(feature_onnx, feature_engine, use_fp16):
        print("Failed to convert feature_runner")
        return 1
    print(f"Created: {feature_engine}")
    
    if not convert_onnx_to_trt(post_onnx, post_engine, use_fp16):
        print("Failed to convert post_runner")
        return 1
    print(f"Created: {post_engine}")
    
    print()
    print("=" * 60)
    print("Export completed successfully!")
    print("=" * 60)
    print()
    print(f"Engine files are saved in: {os.path.abspath(args.output_dir)}")
    print()
    print("You can now use the C++ inference binary:")
    print(f"  ./ff_stereo_inference \\")
    print(f"    --feature_engine {feature_engine} \\")
    print(f"    --post_engine {post_engine} \\")
    print(f"    --left left.png --right right.png \\")
    print(f"    --height {args.height} --width {args.width}")
    
    return 0


if __name__ == '__main__':
    sys.exit(main())
