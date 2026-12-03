"""Compare native colour and coverage buffers in registered reference pixels."""

from pathlib import Path
import argparse, json
import cv2
import numpy as np
from scipy import ndimage as nd
from Turntable import cameras, images


def edge_agreement(a, b, mask):
    # Tolerate a 3-pixel registration error in material seams at the reference resolution.
    mask = cv2.erode(mask.astype("uint8"), np.ones((7, 7), np.uint8)).astype(bool)

    def edges(im):
        light = cv2.cvtColor(im, cv2.COLOR_BGR2LAB)[:, :, 0]
        smooth = cv2.GaussianBlur(light, (3, 3), 0.8)
        return (cv2.Canny(smooth, 22, 49) > 0) & mask

    x, y = edges(a), edges(b)
    precision = np.mean(nd.distance_transform_edt(~y)[x] <= 3.0)
    recall = np.mean(nd.distance_transform_edt(~x)[y] <= 3.0)
    return float(2 * precision * recall / (precision + recall))


def compare(refs, captures, out):
    out.mkdir(exist_ok=True, parents=True)
    result = {}
    rows = []
    for (v, cam), name in zip(cameras().items(), ["Top", "Port", "Bow", "Stern", "Belly"]):
        ref, mask = refs[v]
        lit = cv2.imread(str(captures / (name + "-lit.png")), cv2.IMREAD_UNCHANGED)
        base = cv2.imread(str(captures / (name + "-paint.png")))
        h, w = lit.shape[:2]
        mat = cv2.getRotationMatrix2D((w * 0.5, h * 0.5), -np.rad2deg(cam[4]), 1.0)
        mat[:, 2] += cam[:2] - [w * 0.5, h * 0.5]

        def registered(a):
            return cv2.warpAffine(a, mat, (ref.shape[1], ref.shape[0]))

        model = registered(base)
        shape = registered(lit[:, :, 3]) >= 128
        truth = mask.astype(bool)
        common = shape & truth
        iou = float(common.sum() / (truth | shape).sum())
        f1 = 2 * iou / (1 + iou)
        edge = edge_agreement(ref, model, common)
        lab1 = cv2.cvtColor(ref, cv2.COLOR_BGR2LAB).astype(float)
        lab2 = cv2.cvtColor(model, cv2.COLOR_BGR2LAB).astype(float)
        chroma = np.linalg.norm((lab1 - lab2)[:, :, 1:3], axis=2)
        # Fraction with an a*b* difference <= 12, independent of the two lighting rigs.
        paint = float((chroma[common] <= 12).mean())
        result[name] = dict(silhouette_IoU=iou, silhouette_Dice=f1, seam_F1=edge, chroma_match=paint)
        composite = registered(lit[:, :, :3])
        composite[~shape] = (20, 17, 14)
        overlay = np.zeros_like(ref)
        overlay[truth] = (201, 96, 39)
        overlay[shape] = (55, 158, 201)
        overlay[common] = (177, 181, 180)
        cells = []
        for label, im in [
            ("REFERENCE", ref),
            ("NATIVE  /  LIT", composite),
            ("NATIVE  /  PAINT", model),
            ("SILHOUETTE", overlay),
        ]:
            im = cv2.resize(im, (412, 232), interpolation=cv2.INTER_AREA)
            cv2.putText(
                im, label, (12, 18), cv2.FONT_HERSHEY_SIMPLEX, 0.40, (218, 222, 218), 1, cv2.LINE_AA
            )
            cells.append(im)
        rows.append(np.hstack(cells))
    cv2.imwrite(str(out / "ReferenceComparison.jpg"), np.vstack(rows))
    (out / "Comparison.json").write_text(json.dumps(result, indent=2))
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    for key in ["references", "captures", "output"]:
        parser.add_argument(key, type=Path)
    a = parser.parse_args()
    compare(images(a.references), a.captures, a.output)
