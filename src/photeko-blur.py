#!/usr/bin/env python3
"""
Photeko - automatic background blur ("portrait mode") for one picture.

    photeko-blur.py INPUT OUTPUT LEVEL [MODEL_DIR]

LEVEL is 1..100. People (the salient subject) stay sharp, the rest is blurred.
Uses the U2-Net "human segmentation" model through onnxruntime. The model file
(about 170 MB) is downloaded once, the first time, into MODEL_DIR.
Exit code 0 = OUTPUT written; 2 = missing libraries; 3 = model not available.
"""
import os
import sys
import urllib.request

MODEL = "u2net_human_seg.onnx"
URL = "https://github.com/danielgatis/rembg/releases/download/v0.0.0/" + MODEL


def model_path(mdir):
    os.makedirs(mdir, exist_ok=True)
    path = os.path.join(mdir, MODEL)
    if not os.path.exists(path):
        tmp = path + ".part"
        try:
            urllib.request.urlretrieve(URL, tmp)
            os.replace(tmp, path)
        except Exception as e:  # no internet, blocked...
            sys.stderr.write("Could not download the model: %s\n" % e)
            sys.exit(3)
    return path


def box_blur(a, r):
    """Box blur of radius r over axes 0 and 1 of a float array (edges repeated)."""
    import numpy as np
    if r < 1:
        return a
    for axis in (0, 1):
        pad = [(0, 0)] * a.ndim
        pad[axis] = (r + 1, r)
        p = np.pad(a, pad, mode="edge")
        c = np.cumsum(p, axis=axis, dtype=np.float64)
        n = a.shape[axis]
        hi = np.take(c, range(2 * r + 1, 2 * r + 1 + n), axis=axis)
        lo = np.take(c, range(0, n), axis=axis)
        a = ((hi - lo) / (2 * r + 1)).astype(np.float32)
    return a


def gauss(a, sigma):
    """Gaussian blur approximated by three box blurs."""
    import numpy as np
    r = max(1, int(round(np.sqrt(12 * sigma * sigma / 3 + 1) / 2)))
    for _ in range(3):
        a = box_blur(a, r)
    return a


def main():
    if len(sys.argv) < 4:
        sys.stderr.write(__doc__)
        return 1
    src, dst, level = sys.argv[1], sys.argv[2], int(sys.argv[3])
    mdir = sys.argv[4] if len(sys.argv) > 4 else os.path.expanduser("~/.local/share/photeko/models")
    try:
        import numpy as np
        import onnxruntime as ort
        from PIL import Image, ImageOps
    except ImportError as e:
        sys.stderr.write("Missing library: %s\n" % e)
        return 2

    img = ImageOps.exif_transpose(Image.open(src)).convert("RGB")
    w, h = img.size
    level = max(1, min(100, level))

    # 1. Mask of the people
    sess = ort.InferenceSession(model_path(mdir), providers=["CPUExecutionProvider"])
    small = np.asarray(img.resize((320, 320), Image.BICUBIC), dtype=np.float32)
    small = small / max(small.max(), 1e-6)
    small = (small - [0.485, 0.456, 0.406]) / [0.229, 0.224, 0.225]
    inp = small.transpose(2, 0, 1)[None].astype(np.float32)
    out = sess.run(None, {sess.get_inputs()[0].name: inp})[0][0, 0]
    out = (out - out.min()) / max(out.max() - out.min(), 1e-6)
    mask = Image.fromarray((out * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
    m = np.asarray(mask, dtype=np.float32) / 255.0
    # firmer edges, then a small feather
    m = np.clip((m - 0.5) * 2.2 + 0.5, 0, 1)
    m = gauss(m, max(1.0, max(w, h) / 900.0))
    m = np.clip(m, 0, 1)[..., None]

    # 2. Blurred background (computed on a reduced copy, it is blurry anyway)
    k = min(1.0, 1200.0 / max(w, h))
    sw, sh = max(1, int(w * k)), max(1, int(h * k))
    a = np.asarray(img.resize((sw, sh), Image.LANCZOS), dtype=np.float32)
    ms = np.asarray(mask.resize((sw, sh), Image.BILINEAR), dtype=np.float32)[..., None] / 255.0
    ms = np.clip((ms - 0.5) * 2.2 + 0.5, 0, 1)
    ms = gauss(ms, 1.0)
    bgw = 1.0 - ms
    sigma = max(sw, sh) * (0.002 + 0.016 * level / 100.0)
    # blur only background pixels, so the people do not bleed into it
    num = gauss(a * bgw, sigma)
    den = gauss(bgw, sigma)
    fill = gauss(a, sigma)
    bg = np.where(den > 0.02, num / np.maximum(den, 0.02), fill)
    bg = np.clip(bg, 0, 255).astype(np.uint8)
    bg = np.asarray(Image.fromarray(bg).resize((w, h), Image.BICUBIC), dtype=np.float32)

    # 3. Sharp people over the blurred background
    full = np.asarray(img, dtype=np.float32)
    res = np.clip(m * full + (1 - m) * bg, 0, 255).astype(np.uint8)
    Image.fromarray(res).save(dst, quality=95, subsampling=0)
    return 0


if __name__ == "__main__":
    sys.exit(main())
