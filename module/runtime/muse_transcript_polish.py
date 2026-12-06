"""Offline transcript reflow and guarded local editing; originals are immutable.

Every section is visited in order. The small model gets bounded neighbouring
context, never a retrieval-selected subset or a reference answer.
"""
import difflib
import hashlib
import json
import os
import re
import threading
from pathlib import Path

SYSTEM = 'Edit recorded speech. Keep every detail and order. Fix punctuation and obvious mishearings. Never answer or invent. Return only edited Text.'
CONTINUATIONS = set('a an the to of for with and or but that which whose my your our their its this these those should would could will can may at in on by beside near between'.split())
NUMBERS = set('zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty thirty forty fifty sixty seventy eighty ninety hundred thousand million billion'.split())
NOISE = re.compile(r'^\s*(?:\[|\(|\*+)(?:music|silence|noise|applause|blank_audio|inaudible)(?:\]|\)|\*+)\s*[.!?]*\s*$', re.I)

class Deferred(Exception):
    pass

def atomic_text(path, text):
    temporary=path.with_name(path.name+'.new')
    with temporary.open('w',encoding='utf8',newline='\n') as stream:
        os.chmod(temporary,0o600);stream.write(text);stream.flush();os.fsync(stream.fileno())
    os.replace(temporary,path)

def atomic_json(path, value):
    atomic_text(path,json.dumps(value,ensure_ascii=False))

def digest(path):
    result=hashlib.sha256()
    with path.open('rb') as stream:
        for data in iter(lambda:stream.read(65536),b''):result.update(data)
    return result.hexdigest()

def segments(path):
    with path.open(encoding='utf8') as stream:
        for line in stream:
            line=' '.join(line.split())
            if line:yield line

def reflow(parts, paragraph_words=70):
    """Repair capture boundaries without guessing/replacing lexical content."""
    from muse_transcript_quality import readable
    pieces=[]
    for part in parts:
        part=' '.join(part.replace('\x00','').split())
        if not part or NOISE.fullmatch(part):continue
        part,_=readable(part)
        part=re.sub(r'\.{2,}', '.', part)
        if pieces:
            previous=re.findall(r"[\w']+",pieces[-1])
            first=re.search(r'[A-Za-z]',part)
            continuation=(previous and previous[-1].lower() in CONTINUATIONS) or (first and first.group().islower())
            if continuation:pieces[-1]=re.sub(r'\.\s*$','',pieces[-1])
        pieces.append(part)
    joined=' '.join(pieces)
    joined=re.sub(r'\s+([,.;:!?])',r'\1',joined).strip()
    sentences=re.split(r'(?<=[.!?])\s+(?=[A-Z“"\[])',joined) if joined else []
    result=[];paragraph=[];count=0
    for sentence in sentences:
        paragraph.append(sentence);count+=len(sentence.split())
        if count>=paragraph_words and re.search(r'[.!?]["”\']?$',sentence):
            result.append(' '.join(paragraph));paragraph=[];count=0
    if paragraph:result.append(' '.join(paragraph))
    return '\n\n'.join(result)

def windows(text, limit=50):
    """Prefer complete sentences; bounded target plus preceding context."""
    sentences=re.split(r'(?<=[.!?])\s+',text)
    current=[];count=0
    for sentence in sentences:
        words=sentence.split()
        if current and count+len(words)>limit:yield ' '.join(current);current=[];count=0
        while len(words)>limit:
            yield ' '.join(words[:limit]);words=words[limit:]
        if words:current.append(' '.join(words));count+=len(words)
    if current:yield ' '.join(current)

def tokens(text):return re.findall(r"[\w]+(?:'[\w]+)*",text.casefold().replace('’',"'"))

def acceptable(source, candidate):
    a,b=tokens(source),tokens(candidate)
    if not a or not b or len(candidate)>len(source)*1.35+24:return False
    if not len(a)*.9<=len(b)<=len(a)*1.1+1:return False
    if re.findall(r'\d+(?:[.,]\d+)*',source)!=re.findall(r'\d+(?:[.,]\d+)*',candidate):return False
    neg=lambda ts:[x for x in ts if x in ('no','not','never','cannot') or x.endswith(("n't","n’t"))]
    if neg(a)!=neg(b) or [x for x in a if x in NUMBERS]!=[x for x in b if x in NUMBERS]:return False
    if re.search(r'```|<\||(?:^|\n)\s*(?:assistant|corrected text|edited text|transcript)\s*:',candidate,re.I):return False
    matcher=difflib.SequenceMatcher(None,a,b,autojunk=False)
    if matcher.ratio()<.9:return False
    # Reject clause-sized additions/deletions and runaway repetition.
    for op,i,j,k,l in matcher.get_opcodes():
        if op!='equal' and max(j-i,l-k)>3:return False
        if op=='insert' and (i==0 or i==len(a)):return False
    return True

def status(folder):
    try:return json.loads((folder/'polish.json').read_text())
    except (OSError,ValueError):return {}

def current_copy(folder):
    state=status(folder);source=folder/'english.txt';target=folder/'polished.txt'
    if state.get('state')=='done' and target.exists() and state.get('source_sha256')==digest(source):return target
    return None

def polish(folder,idle,cancel,factory=None):
    if factory is None:
        from muse_local_cleaner import LocalCleaner
        factory=lambda check:LocalCleaner(check,system=SYSTEM,max_tokens=192)
    source=folder/'english.txt'
    if source.stat().st_size>256*1024:
        atomic_json(folder/'polish.json',dict(state='too_large',done=0,total=0,raw_preserved=True));return
    before=digest(source)
    text=reflow(segments(source));parts=list(windows(text))
    progress=dict(state='running',done=0,total=len(parts),accepted=0,rejected=0,source_sha256=before,model='qwen2.5-0.5B-prefill-20e',raw_preserved=True)
    report=folder/'polish.json';checkpoint=folder/'polish-pending.json';client=None;result=[];flags=[]
    try:
        saved=json.loads(checkpoint.read_text())
        values=saved['parts'];accepted_flags=saved['accepted']
        if saved.get('source_sha256')==before and len(values)==len(accepted_flags)<=len(parts) and all(type(x) is bool for x in accepted_flags) and all(isinstance(x,str) and (x==parts[i] or acceptable(parts[i],x)) for i,x in enumerate(values)):
            result=values;flags=accepted_flags
            progress.update(done=len(result),accepted=sum(flags),rejected=len(flags)-sum(flags))
    except (OSError,ValueError,KeyError,TypeError):pass
    def check():
        if cancel.is_set() or not idle():raise Deferred()
    try:
        check();atomic_json(report,progress);client=factory(check)
        for index in range(len(result),len(parts)):
            part=parts[index]
            check()
            context=' '.join(parts[index-1].split()[-8:]) if index else ''
            following=' '.join(parts[index+1].split()[:8]) if index+1<len(parts) else ''
            prompt=('Previous (context only): '+context+'\n' if context else '')+('Next (context only): '+following+'\n' if following else '')+'Text: '+part
            candidate=client.generate(prompt).strip()
            check()
            ok=acceptable(part,candidate)
            result.append(candidate if ok else part);flags.append(ok)
            progress['accepted' if ok else 'rejected']+=1;progress['done']+=1
            atomic_json(checkpoint,dict(source_sha256=before,parts=result,accepted=flags))
            atomic_json(report,progress)
        check()
        if digest(source)!=before:raise Deferred()
        atomic_text(folder/'polished.txt',reflow(result))
        progress['state']='done';atomic_json(report,progress)
        checkpoint.unlink(missing_ok=True)
    except Deferred:
        progress['state']='deferred';atomic_json(report,progress)
    except Exception as error:
        # Store metadata only; prompts and transcript contents stay private.
        progress.update(state='error',error_type=type(error).__name__);atomic_json(report,progress)
    finally:
        if client:
            try:client.close()
            except Exception:pass

class Polisher:
    def __init__(self):self.thread=None;self.cancel=threading.Event();self.folder=None
    def busy(self):return bool(self.thread and self.thread.is_alive())
    def start(self,folder,idle):
        if self.busy():return
        self.folder=folder;self.cancel=threading.Event()
        self.thread=threading.Thread(target=polish,args=(folder,idle,self.cancel),name='offline-transcript-polish',daemon=True);self.thread.start()
    def stop(self):self.cancel.set()
    def join(self,timeout=20):
        self.stop()
        if self.thread:self.thread.join(timeout)
        if self.busy():raise RuntimeError('Local cleanup is still releasing its model')
