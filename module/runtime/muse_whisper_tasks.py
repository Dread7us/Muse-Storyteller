"""Whisper's multilingual token map and private per-decode task handshake.

No network clients. Control/report files contain task and language metadata only.
The native adapter is opt-in; English Muse turns retain their original prefix.
"""
import json
import os
from pathlib import Path

LANGUAGES = ('en zh de es ru ko fr ja pt tr pl ca nl ar sv it id hi fi vi he uk el ms cs ro da hu ta no th ur hr bg lt la mi ml cy sk te fa lv bn sr az sl kn et mk br eu is hy ne mn bs kk sq sw gl mr pa si km sn yo so af oc ka be tg sd gu am yi lo uz fo ht ps tk nn mt sa lb my bo tl mg as tt haw ln ha ba jw su').split()
NAMES = dict(en='English', zh='Chinese', de='German', es='Spanish', ru='Russian',
             ko='Korean', fr='French', ja='Japanese', pt='Portuguese', tr='Turkish',
             ar='Arabic', hi='Hindi', it='Italian', nl='Dutch', vi='Vietnamese')

def language_name(token):
    index = token - 50259
    if not 0 <= index < len(LANGUAGES):
        raise ValueError('Invalid Whisper language token')
    code = LANGUAGES[index]
    return code, NAMES.get(code, code.upper())

class Tasks:
    def __init__(self, control, report):
        self.control, self.report = Path(control), Path(report)
        self.sequence = 0

    def select(self, task=0, language=0):
        temporary = self.control.with_suffix('.new')
        with temporary.open('w', encoding='ascii') as stream:
            os.chmod(temporary, 0o600)
            stream.write('%d %d\n' % (task, language))
        os.replace(temporary, self.control)

    def result(self, task):
        value = json.loads(self.report.read_text())
        if value.get('task') != task or value.get('sequence', 0) <= self.sequence:
            raise RuntimeError('Language adapter did not confirm this decode')
        token = value.get('language_token', 0)
        code, name = language_name(token)
        self.sequence = value['sequence']
        return dict(language=code, language_name=name, language_token=token,
                    confidence=value['confidence'])
