"""Basilisk transactional merge installer. No saves, EXE, or Steam settings writes."""
from __future__ import annotations
import base64, copy, hashlib, json, os, re, shutil, struct, subprocess, time, tomllib
from pathlib import Path
from pykotor.common.misc import ResRef
from pykotor.resource.formats.gff import GFF, GFFStruct, GFFList, read_gff, bytes_gff
from pykotor.resource.formats.erf import ERF, ERFType, read_erf, bytes_erf
from pykotor.resource.formats.rim import read_rim
from pykotor.resource.formats.key import read_key
from pykotor.resource.formats.bif import read_bif
from pykotor.resource.formats.twoda import read_2da, bytes_2da
from pykotor.resource.formats.ncs import read_ncs, bytes_ncs
from pykotor.resource.type import ResourceType as T

class Conflict(RuntimeError): pass

def sha(p):
    p=Path(p)
    if not p.is_file(): return None
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def blob(field):
    if field is None:return None
    g=GFF();g.root._fields['Value']=copy.deepcopy(field)
    return base64.b64encode(bytes_gff(g)).decode('ascii')

def unblob(value):
    return None if value is None else read_gff(base64.b64decode(value)).root._fields['Value']

def delta(before,after,path=()):
    """Only changed fields; identical-length lists recurse, changed lists guarded whole."""
    ops=[]
    for key in sorted(set(before._fields)|set(after._fields)):
        bf=before._fields.get(key);af=after._fields.get(key)
        if blob(bf)==blob(af):continue
        bv=before.value(key) if bf else None;av=after.value(key) if af else None
        if isinstance(bv,GFFStruct) and isinstance(av,GFFStruct):ops+=delta(bv,av,(*path,key))
        elif isinstance(bv,GFFList) and isinstance(av,GFFList) and len(av)>=len(bv):
            for i in range(len(bv)):ops+=delta(bv.at(i),av.at(i),(*path,key,i))
            for i in range(len(bv),len(av)):
                g=GFF();g.root=copy.deepcopy(av.at(i))
                ops.append({'path':[*path,key],'append':base64.b64encode(bytes_gff(g)).decode('ascii'),'index':i,'tag':str(av.at(i).value('Tag')) if av.at(i).exists('Tag') else None})
        else:ops.append({'path':[*path,key],'before':blob(bf),'after':blob(af)})
    return ops

def apply_delta(root,ops,reverse=False):
    for op in ops:
        node=root
        for key in op['path'][:-1]:
            try:node=node.at(key) if isinstance(key,int) else node.value(key)
            except (KeyError,IndexError,AttributeError) as e:raise Conflict(f"Changed resource structure at {op['path']}") from e
        key=op['path'][-1]
        if 'append' in op:
            items=node.value(key);expected=read_gff(base64.b64decode(op['append'])).root
            def same(s):
                g=GFF();g.root=s
                return base64.b64encode(bytes_gff(g)).decode('ascii')==op['append']
            if op['tag']:
                matches=[i for i,s in enumerate(items) if s.exists('Tag') and str(s.value('Tag'))==op['tag']]
                if len(matches)>1:raise Conflict('Duplicate sound object '+op['tag'])
                i=matches[0] if matches else None
            else:i=op['index'] if len(items)>op['index'] else None
            if i is not None:
                if not same(items.at(i)):raise Conflict('Changed appended story entry '+str(op['path']))
                if reverse:items.remove(i)
            elif not reverse:
                if not op['tag'] and len(items)!=op['index']:raise Conflict('Dialogue entry indexes differ')
                items.append(expected)
            continue
        before=op['after' if reverse else 'before'];after=op['before' if reverse else 'after']
        current=blob(node._fields.get(key))
        if current==after:continue
        if current!=before:raise Conflict(f"Another mod changed {'/'.join(map(str,op['path']))}; no files installed.")
        value=unblob(after)
        if value is None:node._fields.pop(key,None)
        else:node._fields[key]=value

def ci_path(root,relative):
    current=Path(root)
    for part in Path(relative).parts:
        if part in ('..','.') or ':' in part:raise Conflict('Unsafe payload path')
        if (current/part).exists():current=current/part
        elif current.exists():
            matches=[x for x in current.iterdir() if x.name.lower()==part.lower()]
            if len(matches)>1:raise Conflict(f'Case-duplicate path: {current / part}')
            current=matches[0] if matches else current/part
        else:current=current/part
        if current.is_symlink() or (current.exists() and getattr(current,'is_junction',lambda:False)()):raise Conflict(f'Linked target unsupported: {current}')
    if not current.resolve().is_relative_to(Path(root).resolve()):raise Conflict('Target escapes game folder')
    return current

def closed():
    if os.name=='nt':
        out=subprocess.run(['tasklist','/FI','IMAGENAME eq swkotor2.exe','/FO','CSV','/NH'],capture_output=True,text=True,creationflags=0x08000000,check=True).stdout
        if 'swkotor2.exe' in out.lower():raise Conflict('Close KOTOR II before installing or uninstalling.')

def capsule(game,module):
    mod=ci_path(game,f'Modules/{module}.mod')
    if mod.exists():return read_erf(mod)
    out=ERF(ERFType.MOD)
    for suffix in ['.rim','_s.rim','_dlg.erf']:
        p=ci_path(game,'Modules/'+module+suffix)
        if p.exists():
            for r in (read_rim(p) if suffix.endswith('.rim') else read_erf(p)):out.set_data(r.resref,r.restype,r.data)
    if not list(out):raise Conflict(f'Missing module: {module}')
    return out

def stock_table(game,name):
    k=read_key(ci_path(game,'chitin.key'))
    e=next(e for e in k.key_entries if str(e.resref).lower()==name)
    # The official 2DA BIF is data/2da.bif on both qualified distributions.
    entries=list(read_bif(ci_path(game,'data/2da.bif')))
    return read_2da(entries[e.resource_id & 0xfffff].data)

def original_resource(game,name,typ):
    k=read_key(ci_path(game,'chitin.key'))
    e=next(e for e in k.key_entries if str(e.resref).lower()==name and e.restype==typ)
    source=ci_path(game,k.bif_entries[e.resource_id>>20].filename.replace('\\','/'))
    with source.open('rb') as f:
        head=f.read(20)
        if head[:8]!=b'BIFFV1  ':raise Conflict('Unrecognized game BIF')
        count,fixed,offset=struct.unpack_from('<III',head,8);index=e.resource_id&0xfffff
        if index>=count:raise Conflict('Invalid game BIF resource index')
        f.seek(offset+16*index);rid,start,size,kind=struct.unpack('<IIII',f.read(16))
        if rid&0xfffff!=index or start+size>source.stat().st_size or size>100_000_000:raise Conflict('Invalid game BIF resource bounds')
        f.seek(start);return f.read(size)

def suppress_original_ship(data):
    """Two mesh flag bytes only; keep recipient skyboxes, textures and other room nodes."""
    b=bytearray(data);seen=set();hits=[]
    def u(o):return struct.unpack_from('<I',b,o)[0]
    def arr(rel,n):
        if n>10000 or rel<0 or 12+rel+n*4>len(b):raise Conflict('Unrecognized room node array')
        return struct.unpack_from('<'+'I'*n,b,12+rel)
    try:
        names=[]
        for off in arr(u(196),u(200)):
            pos=12+off;end=b.index(0,pos)
            if end-pos>64:raise Conflict('Unrecognized room node name')
            names.append(b[pos:end].decode('ascii'))
        def visit(rel):
            if rel in seen or len(seen)>10000:raise Conflict('Invalid room hierarchy')
            seen.add(rel);a=12+rel;name=names[struct.unpack_from('<H',b,a+4)[0]]
            if name.lower()=='warshut':
                if not struct.unpack_from('<H',b,a)[0]&32:raise Conflict('Original ship is not a mesh')
                hits.append(a);b[a+393]=0;b[a+391]=0
            for child in arr(u(a+44),u(a+48)):visit(child)
        visit(u(52))
    except (IndexError,ValueError,struct.error,RecursionError) as e:raise Conflict('Unrecognized room model structure; no files installed') from e
    if len(hits)!=1:raise Conflict('Expected one original Basilisk mesh in room')
    return bytes(b)

def rows_install(table,spec):
    mapping={};before_height=table.get_height()
    for entry in spec['rows']:
        ident=spec['identity']; value=entry['cells'][ident]
        matches=[i for i in range(table.get_height()) if table.get_row(i).get_string(ident)==value]
        if len(matches)>1:raise Conflict('Duplicate Basilisk identity in '+spec['name'])
        old=entry['old'];by_label=spec['name']=='visualeffects'
        if matches:
            i=matches[0]
            row=table.get_row(i)
            for key,val in entry['cells'].items():
                # Existing authored rows must match, otherwise cannot silently clobber an override.
                if row.get_string(key)!=val:raise Conflict(f"Modified Basilisk table entry {value}/{key}")
        else:
            if by_label:
                used=set(table.get_labels());label=old
                while str(label) in used:label+=1
            else:label=table.get_height()
            for key in entry['cells']:
                if key not in table.get_headers():raise Conflict(f"Missing {spec['name']} column {key}")
            i=table.add_row(str(label),entry['cells'])
        mapping[old]=int(table.get_label(i)) if by_label else i
    if spec['name']=='ammunitiontypes' and any(v>254 for v in mapping.values()):raise Conflict('Native ammunition table limit exceeded')
    if spec['name']=='animations' and any(v>=5000 for v in mapping.values()):raise Conflict('Animation table limit exceeded')
    return mapping,before_height

def patch_zuka(data):
    g=read_gff(data);entries=g.root.value('EntryList');replies=g.root.value('ReplyList')
    if len(entries)<=63:raise Conflict('Unrecognized Zuka dialogue')
    e=entries.at(63)
    if str(e.value('Script'))!='a_open_door':raise Conflict('Zuka reveal entry was moved by another mod')
    if str(e.value('Script2')) not in ('','bo_reveal'):raise Conflict('Zuka reveal secondary callback already occupied')
    e.set_resref('Script2',ResRef('bo_reveal'));count=0
    for r in replies:
        first=str(r.value('Script'));second=str(r.value('Script2'))
        if first=='bo_pretravel' and second=='a_to_iziz':count+=1;continue
        if first!='a_to_iziz':continue
        if second:raise Conflict('Zuka departure secondary callback already occupied')
        r.set_resref('Script',ResRef('bo_pretravel'));r.set_resref('Script2',ResRef('a_to_iziz'))
        for n in range(1,6):
            key=f'ActionParam{n}'
            if key in r._fields:r._fields[key+'b']=copy.deepcopy(r._fields[key])
        if 'ActionParamStrA' in r._fields:r._fields['ActionParamStrB']=copy.deepcopy(r._fields['ActionParamStrA'])
        count+=1
    if not count:raise Conflict('No native Zuka departure action found')
    return bytes_gff(g),count

def patch_config(existing,incoming,exe_sha):
    wanted=tomllib.loads(incoming)['patches'];parsed=tomllib.loads(existing) if existing.strip() else {}
    current=parsed.get('patches',[]);ids=[p['id'] for p in current]
    if len(ids)!=len(set(ids)):raise Conflict('Duplicate runtime patch IDs in existing config')
    for p in wanted:
        old=next((x for x in current if x['id']==p['id']),None)
        if old is not None and old!=p:raise Conflict('Runtime configuration differs for '+p['id'])
        if old:continue
        ranges=[(int(h['address']),int(h['address'])+len(h.get('original_bytes',[]))) for h in p.get('hooks',[])]
        for other in current:
            for h in other.get('hooks',[]):
                start=int(h['address']);end=start+len(h.get('original_bytes',[]))
                if any(start<b and a<end for a,b in ranges):raise Conflict('Runtime hook overlaps '+other['id'])
    text=existing
    if re.search(r'^target_version_sha\s*=',text,re.M):
        text=re.sub(r'^target_version_sha\s*=.*$',f'target_version_sha = "{exe_sha.upper()}"',text,count=1,flags=re.M)
    else:text=f'target_version_sha = "{exe_sha.upper()}"\n'+text
    for block in incoming.split('[[patches]]')[1:]:
        p=tomllib.loads('[[patches]]'+block)['patches'][0]
        if p['id'] not in ids:text+='\n[[patches]]'+block
    tomllib.loads(text)
    return text.encode('utf8')

class Plan:
    def __init__(self,game,bundle,log=print):
        self.game=Path(game).resolve();self.bundle=Path(bundle).resolve();self.log=log
        self.meta=json.loads((self.bundle/'manifest.json').read_text());self.files={};self.before={};self.ids={};self.notes=[]
    def add(self,rel,data):
        p=ci_path(self.game,rel);self.before[rel]=sha(p);self.files[rel]=data
    def build(self):
        closed()
        latest=ci_path(self.game,'BasiliskInstaller/latest.json')
        if latest.exists():
            rp=Path(json.loads(latest.read_text())['receipt']).resolve()
            if not rp.is_relative_to(latest.parent.resolve()):raise Conflict('Invalid backup receipt path')
            r=json.loads(rp.read_text())
            if r.get('status')=='installed':raise Conflict('Basilisk is already installed. Uninstall this package before reinstalling or upgrading.')
            if r.get('status')=='prepared':raise Conflict('An unfinished installation has a backup. Use Restore pre-install files before retrying.')
        exe=sha(ci_path(self.game,'swkotor2.exe'))
        if exe not in self.meta['supported_exe_sha256']:raise Conflict('Unsupported swkotor2.exe. This release supports the tested Steam Aspyr stock and full-build executable only. No files changed.')
        if not ci_path(self.game,'dialog.tlk').is_file():raise Conflict('Select the KOTOR II game folder')
        self.log('Verifying package integrity…')
        for f in self.meta['payload']:
            if sha(self.bundle/'payload'/f['path'])!=f['sha256']:raise Conflict('Package file is missing or damaged: '+f['path'])
        self.log('Merging shared tables…')
        for spec in self.meta['tables']:
            rel='Override/'+spec['name']+'.2da';p=ci_path(self.game,rel)
            t=read_2da(p) if p.exists() else stock_table(self.game,spec['name'])
            self.ids[spec['name']],old_height=rows_install(t,spec)
            self.add(rel,bytes_2da(t));self.notes.append(f"{spec['name']}: preserved {old_height} existing rows")
        self.log('Merging story changes into existing modules…')
        capsules={m:capsule(self.game,m) for m in ['403dxn','511ond']}
        for spec in self.meta['gff_patches']:
            rel='Override/'+spec['resource'];p=ci_path(self.game,rel);name,ext=spec['resource'].rsplit('.',1);typ=T.from_extension(ext)
            cap=capsules[spec['module']];raw=p.read_bytes() if p.exists() else cap.get(name,typ)
            if raw is None:raise Conflict('Missing resource '+spec['resource'])
            g=read_gff(raw);apply_delta(g.root,spec['ops']);data=bytes_gff(g)
            if p.exists() or ext=='dlg':self.add(rel,data)
            else:cap.set_data(name,typ,data)
        z=ci_path(self.game,'Override/zuka.dlg');raw=z.read_bytes() if z.exists() else capsules['403dxn'].get('zuka',T.DLG)
        data,count=patch_zuka(raw);self.add('Override/zuka.dlg',data);self.notes.append(f'Preserved {count} native Zuka departure branches')
        for name,cap in capsules.items():self.add('Modules/'+name+'.mod',bytes_erf(cap))
        for name in ['403dxnm','511onda']:
            rel='Override/'+name+'.mdl';p=ci_path(self.game,rel)
            data=p.read_bytes() if p.exists() else original_resource(self.game,name,T.MDL)
            self.add(rel,suppress_original_ship(data))
        for spec in self.meta.get('binary_patches',[]):
            rel=spec['path'];p=ci_path(self.game,rel);stem,ext=p.name.rsplit('.',1)
            raw=p.read_bytes() if p.exists() else original_resource(self.game,stem,T.from_extension(ext))
            if len(raw)!=spec['size']:raise Conflict('Room topology differs: '+rel)
            data=bytearray(raw)
            for part in spec['changes']:
                offset=part['offset'];old=bytes.fromhex(part['before']);new=bytes.fromhex(part['after'])
                if bytes(data[offset:offset+len(old)]) not in (old,new):raise Conflict('Room exit geometry conflicts: '+rel)
                data[offset:offset+len(old)]=new
            self.add(rel,bytes(data))
        ints={old+10000:new+10000 for old,new in self.ids['animations'].items()}
        ints.update(self.ids['spells']);ints.update(self.ids['visualeffects'])
        self.log('Preparing Basilisk assets and relocated references…')
        for f in self.meta['payload']:
            rel=f['path'];p=self.bundle/'payload'/rel;dst=ci_path(self.game,rel)
            if rel=='patch_config.toml':continue
            if rel in ['KotorPatcher.dll','sqlite3.dll','addresses.db','patches/custom-animation-core.dll'] and dst.exists():
                if sha(dst) not in f.get('accepted_existing',[f['sha256']]):raise Conflict('Unqualified shared runtime file: '+rel)
                continue
            if f.get('guard_existing') and dst.exists() and sha(dst) not in f['accepted_existing']:
                raise Conflict('Unrecognized room geometry override: '+rel+'; requires a targeted compatibility patch.')
            data=p
            if p.suffix.lower()=='.ncs':
                script=read_ncs(p)
                for ins in script.instructions:
                    if ins.ins_type.name=='CONSTI' and ins.args[0] in ints:ins.args[0]=ints[ins.args[0]]
                data=bytes_ncs(script)
            elif p.suffix.lower()=='.utc':
                g=read_gff(p);i=g.root.value('Appearance_Type')
                if i in self.ids['appearance']:g.root.set_uint16('Appearance_Type',self.ids['appearance'][i]);data=bytes_gff(g)
            self.add(rel,data)
        config=ci_path(self.game,'patch_config.toml')
        incoming=(self.bundle/'payload/patch_config.toml').read_text(encoding='utf-8-sig')
        self.add('patch_config.toml',patch_config(config.read_text(encoding='utf-8-sig') if config.exists() else '',incoming,exe))
        ini=f"[Basilisk]\nShoulderSpell={self.ids['spells'][299]}\nNoseAmmo={self.ids['ammunitiontypes'][7]}\n"
        self.add('basilisk_install.ini',ini.encode('ascii'))
        self.notes+=['Replaces only OndMov07.bik among movies','Replaces only the Iziz arrival loading screen (load_511OND.tpc)','Saves, Steam Cloud settings and game executable are untouched']
        self.log(f'Preflight passed: {len(self.files)} files planned.')
        return self
    def install(self):
        closed()
        for rel,h in self.before.items():
            if sha(ci_path(self.game,rel))!=h:raise Conflict('File changed since preflight: '+rel)
        base=ci_path(self.game,'BasiliskInstaller');base.mkdir(exist_ok=True)
        tx=base/(time.strftime('%Y%m%d-%H%M%S')+'-'+str(time.time_ns()%1000000));tx.mkdir()
        receipt={'version':self.meta['version'],'game':str(self.game),'status':'prepared','ids':self.ids,'files':[]}
        # Stage every byte and verify every backup before the first runtime write.
        for rel,data in self.files.items():
            dst=ci_path(self.game,rel);h=self.before[rel];backup=tx/'before'/rel;staged=tx/'after'/rel
            if h:
                backup.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dst,backup)
                if sha(backup)!=h:raise Conflict('Backup verification failed: '+rel)
            staged.parent.mkdir(parents=True,exist_ok=True)
            if isinstance(data,Path):
                shutil.copy2(data,staged)
                expected=next(f['sha256'] for f in self.meta['payload'] if f['path']==rel)
            else:
                staged.write_bytes(data);expected=hashlib.sha256(data).hexdigest()
            actual=sha(staged)
            if actual!=expected:raise Conflict('Staging verification failed: '+rel)
            receipt['files'].append({'path':rel,'before':h,'after':actual})
        rp=tx/'receipt.json';rp.write_text(json.dumps(receipt,indent=2))
        (base/'latest.json').write_text(json.dumps({'receipt':str(rp)}))
        written=[];temporary=[]
        try:
            for f in receipt['files']:
                rel=f['path'];dst=ci_path(self.game,rel)
                if sha(dst)!=f['before']:raise Conflict('File changed during installation: '+rel)
                dst.parent.mkdir(parents=True,exist_ok=True)
                tmp=dst.with_name(dst.name+'.basilisk-tmp')
                if tmp.exists():raise Conflict('Pending temporary file: '+str(tmp))
                temporary.append(tmp)
                shutil.copy2(tx/'after'/rel,tmp);os.replace(tmp,dst);written.append(f)
                if sha(dst)!=f['after']:raise Conflict('Installed hash mismatch: '+rel)
            receipt['status']='installed';rp.write_text(json.dumps(receipt,indent=2));(base/'latest.json').write_text(json.dumps({'receipt':str(rp)}))
        except Exception:
            for f in reversed(written):
                dst=ci_path(self.game,f['path'])
                if f['before']:shutil.copy2(tx/'before'/f['path'],dst)
                else:dst.unlink()
            for tmp in temporary:
                if tmp.exists():tmp.unlink()
            receipt['status']='rolled_back';rp.write_text(json.dumps(receipt,indent=2));raise
        self.log('Installation complete. Backup: '+str(tx));return rp

def uninstall(game,log=print):
    closed();game=Path(game).resolve();base=ci_path(game,'BasiliskInstaller')
    latest=json.loads((base/'latest.json').read_text());rp=Path(latest['receipt']).resolve()
    if not rp.is_relative_to(base.resolve()):raise Conflict('Invalid backup receipt path')
    r=json.loads(rp.read_text());tx=rp.parent
    if r['status'] not in ['installed','prepared'] or Path(r['game']).resolve()!=game:raise Conflict('No active install receipt for this folder')
    for f in r['files']:
        allowed=[f['after'],f['before']] if r['status']=='prepared' else [f['after']]
        if sha(ci_path(game,f['path'])) not in allowed:raise Conflict('Changed after installation: '+f['path']+'. No files restored; preserve later mods first.')
        if f['before'] and sha(tx/'before'/f['path'])!=f['before']:raise Conflict('Damaged backup: '+f['path'])
        temp=ci_path(game,f['path']).with_name(Path(f['path']).name+'.basilisk-tmp')
        if temp.exists() and sha(temp)!=f['after']:raise Conflict('Unrecognized pending temporary file: '+str(temp))
    for f in reversed(r['files']):
        dst=ci_path(game,f['path'])
        if f['before']:
            tmp=dst.with_name(dst.name+'.basilisk-restore-tmp');shutil.copy2(tx/'before'/f['path'],tmp);os.replace(tmp,dst)
        elif dst.exists():dst.unlink()
        temp=dst.with_name(dst.name+'.basilisk-tmp')
        if temp.exists():temp.unlink()
    r['status']='uninstalled';rp.write_text(json.dumps(r,indent=2));log('Original files restored. Backups and saves retained.')
