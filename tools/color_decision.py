# SPDX-License-Identifier: GPL-3.0-or-later
"""Relative camera RGB evidence shared by offline and live WarpU trials."""
import numpy as np
from lab_target import CELLS, PALETTE
from warpu_qa import Failure

CHOICES = ('lim601', 'lim709', 'full601', 'full709')
MESSAGES = {
    'incomplete': 'Need complete RGB samples for every patch.',
    'unstable': 'Lock camera exposure, focus and white balance and repeat the trial.',
    'reference_drift': 'Local references drifted. Lock the camera and repeat the trial.',
    'low_contrast': 'Local black and white or the RGB primaries are indistinguishable.',
    'clipping': 'The camera cannot separate levels near black or white. Check exposure.',
    'ambiguous': 'Several settings are too close to distinguish. Keep the current profile.',
    'no_gain': 'The gain over the current profile is within the uncertainty margin.',
    'tail_regression': 'The 95th percentile of the error increased.',
    'shadow_regression': 'Error increased on dark patches.',
    'highlight_regression': 'Error increased on bright patches.',
    'better': 'A single pass favors this setting. Repeat before applying it.',
    'confirmed': 'The improvement repeated in reverse order.',
    'camera_disagreement': 'The second camera did not confirm the same setting.',
}


class MeasurementError(Failure):
    def __init__(self, reason):
        self.reason = reason
        super().__init__(MESSAGES[reason])


# Filter on the actual gray level, not on the position in the flattened
# chart. The four corners and the mode badge are absent from CELLS.
def neutral_indices(low, high):
    return [i for i, cell in enumerate(CELLS)
            if low <= (v := PALETTE[cell] & 255) <= high and PALETTE[cell] == v*0x010101]


DARK = neutral_indices(0, 32)
LIGHT = neutral_indices(224, 255)


def summarize(samples, minimum):
    """Do not let a bad frame disappear in a pooled temporal percentile."""
    try:
        frames = np.asarray(samples, dtype=float)
    except (ValueError, TypeError, OverflowError) as exc:
        raise MeasurementError('incomplete') from exc
    if (frames.ndim != 3 or frames.shape[1:] != (len(CELLS), 3) or
            len(frames) < minimum or not np.isfinite(frames).all()):
        raise MeasurementError('incomplete')
    median = np.median(frames, axis=0)
    deviation = abs(frames - median)
    noise = float(np.percentile(deviation, 95, axis=(1, 2)).max())
    if noise > 6 or np.median(deviation, axis=0).max() > 6:
        raise MeasurementError('unstable')
    return median, noise


def reference(start, end):
    delta = abs(end - start)
    drift = float(np.percentile(delta, 95))
    if drift > 6 or delta.max() > 12:
        raise MeasurementError('reference_drift')
    for board in (start, end):
        # Compare each channel to itself. Max/min across unrelated patches
        # can mask a clipped grayscale wedge or a monochrome capture.
        black, dark, white, light, top = board[[CELLS.index(i) for i in (1, 6, 48, 54, 58)]]
        primaries = board[[CELLS.index(i) for i in (11, 12, 13)]]
        if (min(np.minimum(white, top) - black) < 120 or
                any(primaries[k,k] - max(np.delete(primaries[:,k], k)) < 16 for k in range(3))):
            raise MeasurementError('low_contrast')
        if min(dark - black) < 3 or min(top - light) < 3:
            raise MeasurementError('clipping')
    return (start + end)*.5, drift


def score(delta):
    error = abs(delta)
    return dict(mae=float(error.mean()), p95=float(np.percentile(error, 95)),
                shadow_mae=float(error[DARK].mean()), highlight_mae=float(error[LIGHT].mean()),
                extremes=float(error[DARK + LIGHT].mean()))


def decide(scores, drift, noise):
    """Choose only a clearly separated setting, never break ties by list order."""
    ordered = sorted((m for m in CHOICES if m in scores), key=lambda m: scores[m]['mae'])
    best = ordered[0]
    runner = ordered[1] if len(ordered) > 1 else None
    base, win = scores['base'], scores[best]
    threshold = max(2., drift, noise)
    gain = base['mae'] - win['mae']
    gap = scores[runner]['mae'] - win['mae'] if runner else None
    if gain <= threshold:
        reason = 'no_gain'
    elif gap is not None and gap <= threshold:
        reason = 'ambiguous'
    elif win['p95'] > base['p95']:
        reason = 'tail_regression'
    elif win['shadow_mae'] > base['shadow_mae'] + threshold:
        reason = 'shadow_regression'
    elif win['highlight_mae'] > base['highlight_mae'] + threshold:
        reason = 'highlight_regression'
    else:
        reason = 'better'
    return dict(reason=reason, message=MESSAGES[reason], candidate=best, runner_up=runner,
                drift=drift, noise=noise, gain=gain, threshold=threshold, separation=gap)
