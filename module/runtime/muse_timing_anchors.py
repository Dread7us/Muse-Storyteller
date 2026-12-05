"""Keep usable acoustic anchors when one word/number cannot be aligned.

Times between anchors remain estimates. Expanded pronunciations sharing one
display span are one reader word, so a long identifier stays highlighted until
the following word's anchor rather than advancing through the paragraph early.
"""
import math


def anchored_schedule(words, baseline, anchors, duration):
    if not words or not math.isfinite(duration) or duration <= 0:
        return [], 0
    count = len(words)
    valid_base = len(baseline) == count
    if valid_base:
        times = [float(v[0]) for v in baseline]
        valid_base = all(math.isfinite(t) and 0 <= t < duration for t in times)
        valid_base = valid_base and all(a <= b for a, b in zip(times, times[1:]))
    if not valid_base:
        times = [i * duration / count for i in range(count)]

    groups = []
    for i, word in enumerate(words):
        span = (word[2], word[3])
        if groups and groups[-1][0] == span:
            groups[-1][1].append(i)
        else:
            groups.append((span, [i]))
    accepted = []
    for index, (_, members) in enumerate(groups):
        candidates = [float(anchors[i]) for i in members if i in anchors
                      and isinstance(anchors[i], (int, float))
                      and math.isfinite(anchors[i]) and 0 <= anchors[i] < duration]
        if not candidates:
            continue
        at = min(candidates)
        if accepted:
            previous, before = accepted[-1]
            # Collapsed forced alignment must not jump many displayed words
            # to the same instant. A number's expanded tokens share one group.
            if at - before < .025 * (index - previous):
                continue
        accepted.append((index, at))

    if len(accepted) < 2:
        return [(times[i], word[2], word[3]) for i, word in enumerate(words)], 0

    positions = [times[members[0]] for _, members in groups] + [duration]
    points = [(-1, 0.)] + accepted + [(len(groups), duration)]
    result_times = [0.] * len(groups)
    for (left, start), (right, finish) in zip(points, points[1:]):
        origin = 0. if left < 0 else positions[left]
        distance = positions[right] - origin
        for i in range(max(0, left), right):
            fraction = ((positions[i] - origin) / distance if distance > 0
                        else (i - left) / max(1, right - left))
            result_times[i] = min(duration - .000001,
                                  max(0., start + (finish - start) * fraction))
    schedule = []
    for (_, members), at in zip(groups, result_times):
        for i in members:
            schedule.append((at, words[i][2], words[i][3]))
    return schedule, len(accepted)
