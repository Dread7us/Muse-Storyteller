"""Conservative decoder-loop detection. Never alter the saved raw transcript.

This is a quality flag, not a reconstruction of speech that was not recognized.
Natural short repetition, numeric identifiers and ordinary repeated words survive.
"""
import re

NOTICE = '[Unclear repeated speech omitted; original kept in Tools.]'
NUMBER_WORDS = set('zero oh one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty thirty forty fifty sixty seventy eighty ninety hundred thousand million billion point'.split())

def readable(text):
    words = list(re.finditer(r"\b[\w']+\b", text, re.UNICODE))
    tokens = [word.group().casefold() for word in words]
    spans = []
    i = 0
    while i < len(tokens):
        end = i
        for width in range(1, min(12, (len(tokens)-i)//4)+1):
            unit = tokens[i:i+width]
            # Do not reinterpret codes, counting, telephone/serial numbers.
            if not all(token.isalpha() for token in unit) or all(token in NUMBER_WORDS for token in unit):
                continue
            j = i+width
            while tokens[j:j+width] == unit:
                j += width
            count = (j-i)//width
            if (width == 1 and count >= 12) or (width > 1 and count >= 6 and j-i >= 24):
                end = max(end, j)
        if end > i:
            spans.append((words[i].start(), words[end-1].end()))
            i = end
        else:
            i += 1
    for start, end in reversed(spans):
        text = text[:start]+NOTICE+text[end:]
    return text, bool(spans)
