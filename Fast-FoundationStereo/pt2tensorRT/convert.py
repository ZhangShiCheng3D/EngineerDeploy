"""
Convert Fast-FoundationStereo PyTorch model to TensorRT engines.

This script:
1. Loads the serialized .pth checkpoint.
2. Exports two ONNX subgraphs (feature_runner + post_runner).
3. Converts the ONNX files to TensorRT engines using either:
   - TensorRT Python API (preferred)
   - trtexec command-line tool (fallback)

Usage:
    python pt2tensorRT/convert.py \
        --model_path weights/model_best_bp2_serialize.pth \
        --output_dir pt2tensorRT/output \
        --height 448 \
        --width 640 \
        --max_disp 416 \
        --valid_iters 8

Requirements:
    - torch + cuda
    - onnx (implied by torch.onnx.export)
    - tensorrt Python package OR trtexec binary in PATH
"""

import argparse
import logging
import os
import subprocess
import sys
import warnings

warnings.filterwarnings("ignore")
os.environ["TORCH_COMPILE_DISABLE"] = "1"
os.environ["TORCHDYNAMO_DISABLE"] = "1"

code_dir = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(code_dir, ".."))

import yaml
import torch
import Utils as U
from omegaconf import OmegaConf
from core.foundation_stereo import FastFoundationStereo, TrtFeatureRunner, TrtPostRunner, build_gwc_volume_optimized_pytorch1


def parse_args():
    parser = argparse.ArgumentParser(description="Fast-FoundationStereo PyTorch -> TensorRT converter")
    parser.add_argument("--model_path", type=str,
                        default=os.path.join(code_dir, "..", "weights", "model_best_bp2_serialize.pth"),
                        help="Path to model_best_bp2_serialize.pth")
    parser.add_argument("--output_dir", type=str,
                        default=os.path.join(code_dir, "output"),
                        help="Directory to save ONNX and TRT engines")
    parser.add_argument("--height", type=int, default=448,
                        help="Input image height (must be divisible by 32)")
    parser.add_argument("--width", type=int, default=640,
                        help="Input image width (must be divisible by 32)")
    parser.add_argument("--valid_iters", type=int, default=8,
                        help="Number of GRU updates during forward pass")
    parser.add_argument("--corr_levels", type=int, default=2)
    parser.add_argument("--corr_radius", type=int, default=4)
    parser.add_argument("--n_downsample", type=int, default=2)
    parser.add_argument("--n_gru_layers", type=int, default=1)
    parser.add_argument("--max_disp", type=int, default=416,
                        help="Max disparity; default 416 matches cfg.yaml")
    parser.add_argument("--low_memory", type=int, default=1)
    parser.add_argument("--mixed_precision", action="store_true", default=True)
    parser.add_argument("--fp16", action="store_true", default=True,
                        help="Build FP16 TensorRT engines")
    parser.add_argument("--trtexec", type=str, default="trtexec",
                        help="Path to trtexec binary (used as fallback)")
    parser.add_argument("--trtexec_extra_args", type=str, default="--useCudaGraph",
                        help="Extra arguments passed to trtexec")
    return parser.parse_args()


def export_onnx(args, model):
    os.makedirs(args.output_dir, exist_ok=True)

    feature_runner = TrtFeatureRunner(model).cuda().eval()
    post_runner = TrtPostRunner(model).cuda().eval()

    left_img = torch.randn(1, 3, args.height, args.width).cuda().float() * 255.0
    right_img = torch.randn(1, 3, args.height, args.width).cuda().float() * 255.0

    feature_onnx_path = os.path.join(args.output_dir, "feature_runner.onnx")
    post_onnx_path = os.path.join(args.output_dir, "post_runner.onnx")

    logging.info("Exporting feature_runner.onnx ...")
    torch.onnx.export(
        feature_runner,
        (left_img, right_img),
        feature_onnx_path,
        opset_version=17,
        input_names=["left", "right"],
        output_names=["features_left_04", "features_left_08",
                      "features_left_16", "features_left_32",
                      "features_right_04", "stem_2x"],
        do_constant_folding=True,
        dynamo=False,
    )
    logging.info(f"Saved {feature_onnx_path}")

    with torch.no_grad():
        features_left_04, features_left_08, features_left_16, features_left_32, features_right_04, stem_2x = \
            feature_runner(left_img, right_img)
        # Dummy GWC volume: shape (B, cv_group, max_disp//4, H//4, W//4)
        B = features_left_04.shape[0]
        _, _, H4, W4 = features_left_04.shape
        gwc_volume = torch.randn(
            B, model.cv_group, args.max_disp // 4, H4, W4,
            device=features_left_04.device, dtype=torch.float16
        )

    logging.info("Exporting post_runner.onnx ...")
    torch.onnx.export(
        post_runner,
        (features_left_04.float(), features_left_08.float(),
         features_left_16.float(), features_left_32.float(),
         features_right_04.float(), stem_2x.float(),
         gwc_volume.float()),
        post_onnx_path,
        opset_version=17,
        input_names=["features_left_04", "features_left_08",
                     "features_left_16", "features_left_32",
                     "features_right_04", "stem_2x", "gwc_volume"],
        output_names=["disp"],
        do_constant_folding=True,
        dynamo=False,
    )
    logging.info(f"Saved {post_onnx_path}")

    # Save metadata yaml for downstream inference
    cfg_path = os.path.join(args.output_dir, "onnx.yaml")
    cfg = OmegaConf.to_container(model.args)
    cfg["image_size"] = [args.height, args.width]
    with open(cfg_path, "w") as f:
        yaml.safe_dump(cfg, f)
    logging.info(f"Saved metadata {cfg_path}")

    return feature_onnx_path, post_onnx_path


def onnx_to_trt_with_api(onnx_path: str, engine_path: str, fp16: bool = True):
    """Convert ONNX to TensorRT engine using TensorRT Python API."""
    import tensorrt as trt

    logger = trt.Logger(trt.Logger.WARNING)
    builder = trt.Builder(logger)
    network = builder.create_network(
        1 << int(trt.NetworkDefinitionCreationFlag.EXPLICIT_BATCH)
    )
    parser = trt.OnnxParser(network, logger)

    with open(onnx_path, "rb") as f:
        if not parser.parse(f.read()):
            for error in range(parser.num_errors):
                print(parser.get_error(error))
            raise RuntimeError(f"Failed to parse ONNX {onnx_path}")

    config = builder.create_builder_config()
    if fp16:
        config.set_flag(trt.BuilderFlag.FP16)

    profile = builder.create_optimization_profile()
    for i in range(network.num_inputs):
        inp = network.get_input(i)
        shape = inp.shape
        # Dynamic batch on the first dimension only; keep spatial dims static
        if shape[0] == -1:
            min_shape = [1] + list(shape[1:])
            opt_shape = [1] + list(shape[1:])
            max_shape = [8] + list(shape[1:])
            profile.set_shape(inp.name, min_shape, opt_shape, max_shape)
        else:
            profile.set_shape(inp.name, list(shape), list(shape), list(shape))
    config.add_optimization_profile(profile)

    serialized_engine = builder.build_serialized_network(network, config)
    if serialized_engine is None:
        raise RuntimeError(f"Failed to build TensorRT engine for {onnx_path}")

    with open(engine_path, "wb") as f:
        f.write(serialized_engine)
    logging.info(f"Saved TensorRT engine {engine_path}")


def onnx_to_trt_with_trtexec(onnx_path: str, engine_path: str, trtexec: str, extra_args: str, fp16: bool = True):
    """Convert ONNX to TensorRT engine using trtexec CLI."""
    cmd = [trtexec, f"--onnx={onnx_path}", f"--saveEngine={engine_path}"]
    if fp16:
        cmd.append("--fp16")
    if extra_args:
        cmd.extend(extra_args.split())
    logging.info(f"Running: {' '.join(cmd)}")
    subprocess.run(cmd, check=True)
    logging.info(f"Saved TensorRT engine {engine_path}")


def convert_onnx_to_trt(feature_onnx: str, post_onnx: str, output_dir: str, args):
    feature_engine = os.path.join(output_dir, "feature_runner.engine")
    post_engine = os.path.join(output_dir, "post_runner.engine")

    try:
        import tensorrt as trt
        has_trt_api = True
    except Exception:
        has_trt_api = False

    trtexec_path = args.trtexec
    has_trtexec = subprocess.run([trtexec_path, "--help"], capture_output=True).returncode == 0

    if has_trt_api:
        logging.info("Using TensorRT Python API for conversion.")
        onnx_to_trt_with_api(feature_onnx, feature_engine, fp16=args.fp16)
        onnx_to_trt_with_api(post_onnx, post_engine, fp16=args.fp16)
    elif has_trtexec:
        logging.info("TensorRT Python API not available; falling back to trtexec.")
        onnx_to_trt_with_trtexec(feature_onnx, feature_engine, trtexec_path, args.trtexec_extra_args, fp16=args.fp16)
        onnx_to_trt_with_trtexec(post_onnx, post_engine, trtexec_path, args.trtexec_extra_args, fp16=args.fp16)
    else:
        raise RuntimeError(
            "Neither TensorRT Python API nor trtexec is available. "
            "Please install TensorRT (pip install tensorrt) or ensure trtexec is in your PATH."
        )

    return feature_engine, post_engine


def main():
    args = parse_args()
    U.set_logging_format()
    torch.autograd.set_grad_enabled(False)

    assert args.height % 32 == 0 and args.width % 32 == 0, \
        "height and width must be divisible by 32"

    logging.info(f"Loading model from {args.model_path}")
    if not os.path.exists(args.model_path):
        raise FileNotFoundError(f"Model not found: {args.model_path}")

    model = torch.load(args.model_path, map_location="cpu", weights_only=False)
    model.args.max_disp = args.max_disp
    model.args.valid_iters = args.valid_iters
    model.cuda().eval()

    logging.info("Step 1/2: Exporting ONNX models ...")
    feature_onnx, post_onnx = export_onnx(args, model)

    logging.info("Step 2/2: Converting ONNX -> TensorRT engines ...")
    feature_engine, post_engine = convert_onnx_to_trt(feature_onnx, post_onnx, args.output_dir, args)

    logging.info("=" * 60)
    logging.info("Conversion complete!")
    logging.info(f"  ONNX:      {args.output_dir}")
    logging.info(f"  Engines:   {args.output_dir}")
    logging.info("=" * 60)


if __name__ == "__main__":
    main()
