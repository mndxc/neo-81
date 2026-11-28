"""Minimal KiCad s-expression reader/writer."""
import re
TOK = re.compile(r'\s*(\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+)')
class Sym(str):
    pass
def parse(text):
    stack=[[]]; pos=0
    for m in TOK.finditer(text):
        t=m.group(1)
        if t=='(':
            stack.append([])
        elif t==')':
            x=stack.pop(); stack[-1].append(x)
        elif t.startswith('"'):
            stack[-1].append(bytes(t[1:-1],'utf-8').decode('unicode_escape') if '\\' in t else t[1:-1])
        else:
            stack[-1].append(Sym(t))
    return stack[0][0]
def q(s):
    return '"'+s.replace('\\','\\\\').replace('"','\\"').replace('\n','\\n')+'"'
def dump(x, ind=0):
    if isinstance(x, list):
        if not x: return '()'
        simple = all(not isinstance(e, list) for e in x)
        if simple:
            return '('+' '.join(dump(e) for e in x)+')'
        out='('+dump(x[0])
        for e in x[1:]:
            if isinstance(e,list):
                out+='\n'+'\t'*(ind+1)+dump(e,ind+1)
            else:
                out+=' '+dump(e)
        return out+'\n'+'\t'*ind+')'
    if isinstance(x, Sym): return str(x)
    if isinstance(x, bool): return 'yes' if x else 'no'
    if isinstance(x, (int,float)):
        s=('%.4f'%x).rstrip('0').rstrip('.')
        return s if s not in ('-0','') else '0'
    return q(x)
def find(node, key):
    return [e for e in node if isinstance(e,list) and e and e[0]==key]
def find1(node,key):
    r=find(node,key); return r[0] if r else None
_libcache={}
import os
KICAD = os.environ.get('KICAD_APP', '/Applications/KiCad/KiCad.app')
LIBDIR = KICAD + '/Contents/SharedSupport/symbols'
def load_lib(path):
    if path not in _libcache:
        _libcache[path]=parse(open(path).read())
    return _libcache[path]
def get_symbol(path, name):
    lib=load_lib(path)
    for s in find(lib,'symbol'):
        if s[1]==name:
            ext=find1(s,'extends')
            if ext:
                base=get_symbol(path, ext[1])
                import copy
                b=copy.deepcopy(base); b[1]=name
                # override properties
                props={p[1]:p for p in find(s,'property')}
                for i,e in enumerate(b):
                    if isinstance(e,list) and e and e[0]=='property' and e[1] in props:
                        b[i]=props.pop(e[1])
                for p in props.values(): b.append(p)
                for e in b:
                    if isinstance(e,list) and e and e[0]=='symbol':
                        e[1]=e[1].replace(ext[1],name,1)
                return b
            return s
    raise KeyError(name)
def pins(sym):
    out=[]
    def walk(n, unit):
        for e in n:
            if isinstance(e,list) and e:
                if e[0]=='symbol':
                    m=re.search(r'_(\d+)_(\d+)$', e[1]); walk(e, int(m.group(1)) if m else unit)
                elif e[0]=='pin':
                    at=find1(e,'at'); nm=find1(e,'name')[1]; nu=find1(e,'number')[1]
                    out.append(dict(type=str(e[1]),shape=str(e[2]),x=float(at[1]),y=float(at[2]),rot=float(at[3]) if len(at)>3 else 0,
                        len=float(find1(e,'length')[1]),name=nm,num=nu,unit=unit,hidden=any(x==Sym('hide') or (isinstance(x,list) and x and x[0]=='hide') for x in e)))
    walk(sym,0)
    return out
