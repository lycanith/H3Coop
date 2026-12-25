"""Reads the game's own layouts: what scenes and prefabs are made of (places, sizes, texts, which button calls what, values
set in the editor). Read-only. Code: tools/game.py. In WSL:

    wsl python3 tools/hdog.py find FIELD          every object that has a field of this name, with its plain values
    wsl python3 tools/hdog.py tree FIELD [N]      the N-th of them (0) with everything below it: places, texts, buttons

FIELD is a serialized field's name as tools/game.sh class shows it, e.g. followHeadSpeed for PauseMenu. The files come from
Venture's games folder (footlong.base.hdog): never copy anything of them into the repository. HDOG=PATH: another file."""
import ctypes, glob, lzma, os, struct, subprocess, sys, tempfile, zlib

LZ4 = r"""
# include <string.h>
int lz4d(const unsigned char*s,int n,unsigned char*d,int cap){const unsigned char*e=s+n;unsigned char*o=d,*oe=d+cap;
while(s<e){unsigned t=*s++;unsigned l=t>>4;if(l==15){unsigned b;do{if(s>=e)return -1;b=*s++;l+=b;}while(b==255);}
if(l>(unsigned)(e-s)||l>(unsigned)(oe-o))return -2;memcpy(o,s,l);o+=l;s+=l;if(s>=e)break;if(e-s<2)return -3;unsigned f=s[0]|s[1]<<8;s+=2;if(!f||f>o-d)return -4;
unsigned m=t&15;if(m==15){unsigned b;do{if(s>=e)return -5;b=*s++;m+=b;}while(b==255);}m+=4;if(m>(unsigned)(oe-o))return -6;while(m--){*o=o[-(long)f];o++;}}return o-d;}
"""

def lz4(b, n):
    if not hasattr(lz4, "lib"):
        d = tempfile.mkdtemp()
        with open(d + "/l.c", "w") as f:
            f.write(LZ4)
        subprocess.check_call(["gcc", "-O2", "-shared", "-fPIC", "-o", d + "/l.so", d + "/l.c"])
        lz4.lib = ctypes.CDLL(d + "/l.so")
    o = ctypes.create_string_buffer(n)
    if lz4.lib.lz4d(b, len(b), o, n) != n:
        raise ValueError("a block that can't be unpacked")
    return o.raw

def dec(b,n,k):
    if k==0: return b
    if k in(2,3): return lz4(b,n)
    if k==1:
        p=b[0]; ds=struct.unpack('<I',b[1:5])[0]
        return lzma.decompress(b[5:],lzma.FORMAT_RAW,filters=[{'id':lzma.FILTER_LZMA1,'dict_size':ds,'lc':p%9,'lp':(p//9)%5,'pb':p//45}])
    raise Exception(k)
class Bundle:
    def __init__(s,f,at):
        f.seek(at); h=f.read(256); assert h[:7]==b'UnityFS',(at,h[:16])
        p=12; p=h.index(b'\0',p)+1; p=h.index(b'\0',p)+1
        s.size,c,u,fl=struct.unpack('>qIII',h[p:p+20]); p+=20
        p=(p+15)&~15
        s.f=f; s.at=at
        if fl&0x80: f.seek(at+s.size-c); bi=f.read(c); data=at+p
        else: f.seek(at+p); bi=f.read(c); data=at+p+c
        if fl&0x200: data=at+(((data-at)+15)&~15)
        bi=dec(bi,u,fl&63); q=16; n=struct.unpack('>I',bi[q:q+4])[0]; q+=4; s.blocks=[]; un=0; cp=data
        for i in range(n):
            a,b,g=struct.unpack('>IIH',bi[q:q+10]); q+=10; s.blocks.append((un,a,cp,b,g&63)); un+=a; cp+=b
        n=struct.unpack('>I',bi[q:q+4])[0]; q+=4; s.nodes=[]
        for i in range(n):
            o,z,g=struct.unpack('>qqI',bi[q:q+20]); q+=20; e=bi.index(b'\0',q); s.nodes.append((bi[q:e].decode(),o,z,g)); q=e+1
    def read(s,o,z):
        r=[]
        for u,a,cp,b,k in s.blocks:
            if u+a<=o or u>=o+z: continue
            s.f.seek(cp); d=dec(s.f.read(b),a,k); r.append(d[max(0,o-u):max(0,min(a,o+z-u))])
        return b''.join(r)
def bundles(path):
    f=open(path,'rb'); end=os.path.getsize(path); f.seek(5); z=zlib.decompressobj(31); at=5  # "HDOG", a byte, a gzip table of contents
    while not z.eof:
        d=f.read(1<<16); at+=len(d); z.decompress(d)
    at-=len(z.unused_data)
    while at<end:
        f.seek(at)
        if f.read(7)!=b'UnityFS': break
        b=Bundle(f,at); yield b; at+=b.size

C="AABB AnimationClip AnimationCurve AnimationState Array Base BitField bitset bool char ColorRGBA Component data deque double dynamic_array FastPropertyName first float Font GameObject Generic~Mono GradientNEW GUID GUIStyle int list long~long map Matrix4x4f MdFour MonoBehaviour MonoScript m_ByteSize m_Curve m_EditorClassIdentifier m_EditorHideFlags m_Enabled m_ExtensionPtr m_GameObject m_Index m_IsArray m_IsStatic m_MetaFlag m_Name m_ObjectHideFlags m_PrefabInternal m_PrefabParentObject m_Script m_StaticEditorFlags m_Type m_Version Object pair PPtr<Component> PPtr<GameObject> PPtr<Material> PPtr<MonoBehaviour> PPtr<MonoScript> PPtr<Object> PPtr<Prefab> PPtr<Sprite> PPtr<TextAsset> PPtr<Texture> PPtr<Texture2D> PPtr<Transform> Prefab Quaternionf Rectf RectInt RectOffset second set short size SInt16 SInt32 SInt64 SInt8 staticvector string TextAsset TextMesh Texture Texture2D Transform TypelessData UInt16 UInt32 UInt64 UInt8 unsigned~int unsigned~long~long unsigned~short vector Vector2f Vector3f Vector4f m_ScriptingClassIdentifier Gradient Type* int2_storage int3_storage BoundsInt m_CorrespondingSourceObject m_PrefabInstance m_PrefabAsset FileSize Hash128 RenderingLayerMask"
COM=b'\0'.join(x.replace('~',' ').encode() for x in C.split())+b'\0'
def cs(b,o):
    e=b.find(b'\0',o)
    return b[o:e].decode() if 0<=o<len(b) and e>=0 else '?%d'%o
P={'bool':'?','SInt8':'b','UInt8':'B','char':'B','SInt16':'h','short':'h','UInt16':'H','unsigned short':'H','int':'i','SInt32':'i','Type*':'I','unsigned int':'I','UInt32':'I','SInt64':'q','long long':'q','UInt64':'Q','unsigned long long':'Q','FileSize':'Q','float':'f','double':'d'}
class N:
    __slots__=('t','n','a','k','l')
class SF:
    def __init__(s,b):
        s.b=b; e='>' if b[16] else '<'; v=struct.unpack('>I',b[8:12])[0]; assert v>=22,v
        s.off=struct.unpack('>q',b[32:40])[0]; p=48
        p=b.index(b'\0',p)+1; p+=4; tt=b[p]; p+=1
        n=struct.unpack(e+'i',b[p:p+4])[0]; p+=4; s.types=[]
        for i in range(n):
            cid,_,sti=(struct.unpack(e+'i',b[p:p+4])[0],b[p+4],struct.unpack(e+'h',b[p+5:p+7])[0]); p+=7
            if cid==114: p+=16
            p+=16; root=None
            if tt:
                nc,ss=struct.unpack(e+'ii',b[p:p+8]); p+=8; st=b[p+32*nc:p+32*nc+ss]; stack=[]
                for j in range(nc):
                    ver,lv,fl,to,no,bs,ix,mf=struct.unpack(e+'HBBIIiiI',b[p+32*j:p+32*j+24]); g=lambda o:cs(COM,o&0x7fffffff) if o>>31 else cs(st,o)
                    x=N(); x.t,x.n,x.a,x.k,x.l=g(to),g(no),bool(mf&0x4000),[],lv; del stack[lv:]
                    if stack: stack[-1].k.append(x)
                    else: root=x
                    stack.append(x)
                p+=32*nc+ss; d=struct.unpack(e+'i',b[p:p+4])[0]; p+=4+4*d
            s.types.append((cid,sti,root))
        n=struct.unpack(e+'i',b[p:p+4])[0]; p+=4; s.o={}
        for i in range(n):
            p=(p+3)&~3; pid,st,z,ty=struct.unpack(e+'qqIi',b[p:p+24]); p+=24; s.o[pid]=(st,z,ty)
        n=struct.unpack(e+'i',b[p:p+4])[0]; p+=4; s.scripts=[]
        for i in range(n):
            f=struct.unpack(e+'i',b[p:p+4])[0]; p+=4; p=(p+3)&~3; s.scripts.append((f,struct.unpack(e+'q',b[p:p+8])[0])); p+=8
        s.e=e; s.c={}
    def cid(s,pid): return s.types[s.o[pid][2]][0]
    def rd(s,x,p):
        b=s.b
        if x.t in P: f=s.e+P[x.t]; z=struct.calcsize(f); v=struct.unpack(f,b[p:p+z])[0]; p+=z
        elif x.t=='string': n=struct.unpack(s.e+'i',b[p:p+4])[0]; v=b[p+4:p+4+n].decode('utf8','replace'); p=(p+4+n+3)&~3
        elif x.k and x.k[0].t=='Array' and len(x.k)==1: v,p=s.rd(x.k[0],p)
        elif x.t in('Array','TypelessData'):
            n=struct.unpack(s.e+'i',b[p:p+4])[0]; p+=4; d=x.k[1]
            if d.t in P and struct.calcsize(P[d.t])==1: v=b[p:p+n]; p+=n
            else:
                v=[]
                for i in range(n): y,p=s.rd(d,p); v.append(y)
        else:
            v={}
            for k in x.k: v[k.n],p=s.rd(k,p)
        if x.a or (x.t not in P and x.k and x.k[0].t=='Array' and x.k[0].a): p=(p+3)&~3
        return v,p
    def get(s,pid):
        if pid not in s.c: st,z,ty=s.o[pid]; s.c[pid]=s.rd(s.types[ty][2],s.off+st)[0]
        return s.c[pid]
    def fields(s,ty): return [k.n for k in s.types[ty][2].k]

def tree(s,tr,d,out,mx=9):
    t=s.get(tr); g=s.get(t['m_GameObject']['m_PathID']); c=[]; txt=''
    for q in g['m_Component']:
        i=q['component']['m_PathID']
        if i not in s.o: continue
        k=s.cid(i)
        if k==114:
            fs=set(s.fields(s.o[i][2])); m=s.get(i)
            if 'm_text' in fs: txt=' TEXT %r size %s auto %s %s-%s align %s/%s'%(m['m_text'][:60],m['m_fontSize'],m['m_enableAutoSizing'],m['m_fontSizeMin'],m['m_fontSizeMax'],m.get('m_HorizontalAlignment'),m.get('m_VerticalAlignment')); c.append('Text')
            elif 'm_OnClick' in fs:
                c.append('Button:'+','.join(x['m_MethodName']+'('+str(x['m_Arguments']['m_IntArgument'])+')mode%d'%x['m_Mode'] for x in m['m_OnClick']['m_PersistentCalls']['m_Calls']))
            elif '_clickEvent' in fs and 'OnClick' in fs:
                c.append('Reactive:'+','.join(x['m_MethodName']+' mode%d'%x['m_Mode'] for x in m['OnClick']['m_PersistentCalls']['m_Calls']))
            elif 'm_ChildForceExpandWidth' in fs: c.append('LayoutGroup spacing %s pad %s align %s ctl %s/%s'%(m.get('m_Spacing'),m['m_Padding'],m['m_ChildAlignment'],m['m_ChildControlWidth'],m['m_ChildControlHeight']))
            elif 'm_Sprite' in fs: c.append('Image %s'%[round(x,2) for x in m['m_Color'].values()])
            else: c.append('MB{'+','.join([x for x in s.fields(s.o[i][2]) if x not in('m_GameObject','m_Enabled','m_Script','m_Name','m_EditorHideFlags','m_EditorClassIdentifier')][:6])+'}')
        elif k not in(4,224,222): c.append('c%d'%k)
    r=''
    if 'm_SizeDelta' in t: v=lambda k:tuple(round(z,3) for z in t[k].values()); r=' pos%s size%s anch%s%s piv%s'%(v('m_AnchoredPosition'),v('m_SizeDelta'),v('m_AnchorMin'),v('m_AnchorMax'),v('m_Pivot'))
    ls=tuple(round(z,5) for z in t['m_LocalScale'].values())
    out.append('  '*d+('' if g['m_IsActive'] else '[OFF] ')+g['m_Name']+r+('' if ls==(1,1,1) else ' scale%s'%(ls,))+txt+' | '+'; '.join(c))
    if d<mx:
        for q in t['m_Children']: tree(s,q['m_PathID'],d+1,out,mx)
def comp(s,gid):
    for q in s.get(gid)['m_Component']:
        i=q['component']['m_PathID']
        if i in s.o and s.cid(i) in(4,224): return i

def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("find", "tree"):
        sys.exit(__doc__)
    path = os.environ.get("HDOG") or next(iter(sorted(glob.glob("/mnt/c/Users/*/AppData/Local/Venture/games/com.rustltd.h3vr2/*/footlong.base.hdog"))), None)
    if not path:
        sys.exit("footlong.base.hdog isn't there: has Venture installed the game on this PC?")
    field, want, n = sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 0, 0
    for b in bundles(path):
        for x in b.nodes:
            if x[0].endswith((".resS", ".resource")):
                continue
            d = b.read(x[1], x[2])
            if field.encode() not in d:
                continue
            s = SF(d)
            for pid, (st, z, ty) in s.o.items():
                if s.types[ty][0] != 114 or not s.types[ty][2] or field not in s.fields(ty):
                    continue
                m = s.get(pid)
                g = m.get("m_GameObject", {}).get("m_PathID", 0)
                name = s.get(g)["m_Name"] if g in s.o else m.get("m_Name", "")
                if sys.argv[1] == "find":
                    print(n, name, {k: v for k, v in m.items() if not k.startswith("m_") and isinstance(v, (str, int, float))})
                elif n == want:
                    if g not in s.o:
                        sys.exit(f"{name} isn't in a scene or prefab: it has only values (find)")
                    o = []
                    tree(s, comp(s, g), 0, o)
                    print("\n".join(o))
                    return
                n += 1
    print(n, "found")

if __name__ == "__main__":
    main()
