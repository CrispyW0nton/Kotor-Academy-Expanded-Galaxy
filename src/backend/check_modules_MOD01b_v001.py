"""Read-only install qualification, re-resolving resource winners at every launch.

Writes only a new versioned status file in the chosen project output directory.
Never promotes candidates, edits receipts or installs maps. No network.
"""
from __future__ import annotations
import argparse, configparser, hashlib, json, os, re, sys, time, zipfile
from pathlib import Path
sys.dont_write_bytecode=True
import convert_modules_MOD01b_v001 as batch
ROOT=batch.ROOT

def safe_path(root,relative):
    p=(root/relative).resolve()
    if not p.is_relative_to(root.resolve()):raise ValueError('manifest path escapes batch')
    return p

def semantic(fp):
    def visit(v):
        if isinstance(v,dict):return {k:visit(x) for k,x in v.items() if k not in ('mtime_ns','sha256') or k=='sha256' and 'path' in v}
        if isinstance(v,list):return [visit(x) for x in v]
        return v
    return visit(fp)

class QuickResources(batch.Resources):
    def __init__(self,game,prior):
        self.prior={};self.hashed=0;self.quick=0
        for fp in prior:
            for rec in list(fp.get('resources',{}).values())+fp.get('module_sources',[])+[fp.get('chitin_key',{})]:
                if 'path' in rec:self.prior.setdefault(str(Path(rec['path']).resolve()),rec)
        super().__init__(game)
    def file_record(self,path):
        p=Path(path).resolve();st=p.stat();old=self.prior.get(str(p))
        if old and old.get('size')==st.st_size and old.get('mtime_ns')==st.st_mtime_ns:
            self.quick+=1;return {k:old[k] for k in ('path','size','mtime_ns','sha256')}
        self.hashed+=1;return super().file_record(p)

def check(game,manifest_path):
    data=json.loads(manifest_path.read_text(encoding='utf-8'));root=manifest_path.parent
    if data.get('schema')!='MOD01b manifest v1':raise ValueError('manifest version')
    rows=data['modules'];resolver=QuickResources(game,[r.get('source_fingerprint') or {} for r in rows])
    results=[];package=None;package_error=None
    if data.get('pk3'):
        package=safe_path(root,data['pk3'])
        if not package.is_file() or batch.file_digest(package)!=data.get('pk3_sha256'):package_error='stale'
    for row in rows:
        name=row['module']
        if not re.fullmatch('[a-z0-9_]{1,16}',name):raise ValueError('invalid manifest module')
        status=row['status'];reason=status
        if status=='READY':
            try:
                if package_error:reason=package_error
                elif not package:reason='missing'
                elif not row.get('source_fingerprint'):reason='stale'
                elif semantic(resolver.refresh_fingerprint(name,row))!=semantic(row['source_fingerprint']):reason='stale'
                elif any(x.get('ambiguous_siblings') for x in resolver.used.values()):reason='stale'
                elif row.get('runtime_abi')!=2:reason='version'
                else:
                    with zipfile.ZipFile(package) as z:
                        bsp=z.read('maps/kja_'+name+'.bsp');metadata=z.read('maps/kja_'+name+'.objects2')
                    reason='READY' if batch.digest(bsp)==row['map_sha256'] and batch.digest(metadata)==row.get('objects2_sha256') else 'stale'
            except (OSError,ValueError,KeyError,zipfile.BadZipFile) as e:reason='stale'
        elif status not in ('missing','stale','no_collision'):reason='unqualified'
        results.append({'module':name,'status':reason,'source_status':status})
    return {'schema':'MOD01b launch v1','manifest':str(manifest_path.resolve()),'modules':results,
            'quick_container_checks':resolver.quick,'container_hash_checks':resolver.hashed,
            'package':str(package) if package else None,'package_sha256':data.get('pk3_sha256')}

def write_status(result,out):
    out=out.resolve()
    if not out.is_relative_to(ROOT):raise ValueError('output must stay in project')
    out.mkdir(parents=True,exist_ok=True);stamp=str(time.time_ns())
    status=out/('kja_modules_status_MOD01b_'+stamp+'.ini')
    with status.open('x',encoding='ascii') as f:
        f.write('[launch]\nprotocol=2\n')
        for row in result['modules']:f.write('[module.'+row['module']+']\nstatus='+row['status']+'\n')
    with status.with_suffix('.json').open('x',encoding='utf-8') as f:json.dump(result,f,indent=2)
    return status

def launch_args(game,base,home):
    # Called by the existing launcher after its existing mapping ownership check.
    # Runtime manifests are explicit REL01 deployment inputs; research output is
    # never silently installed or promoted into a player's launch.
    manifest=Path(base)/'base/kja_modules_manifest_v001.json'
    try:result=check(Path(game),manifest)
    except (OSError,ValueError,KeyError) as e:result={'schema':'MOD01b launch v1','modules':[], 'error':str(e)}
    # Refuse shadowing maps: a loose/home BSP can outrank the checked package.
    # REL01 must install the manifest's single namespaced package in base/base.
    ready={x['module'] for x in result['modules'] if x['status']=='READY'}
    if ready:
        expected=Path(result['package']).resolve()
        for directory in (Path(base)/'base',Path(home)/'base'):
            for name in ready:
                if (directory/'maps'/('kja_'+name+'.bsp')).exists():
                    for row in result['modules']:
                        if row['module']==name:row['status']='stale'
            for p in directory.glob('*.pk3'):
                if p.resolve()==expected:continue
                try:
                    with zipfile.ZipFile(p) as z:shadows={n[9:-4] for n in z.namelist() if n.startswith('maps/kja_') and n.endswith('.bsp')}
                    for row in result['modules']:
                        if row['module'] in shadows:row['status']='stale'
                except zipfile.BadZipFile:pass
    status=write_status(result,Path(home)/'mod01b_launch')
    bad=[x['module'] for x in result['modules'] if x['status']!='READY']
    print('MOD01b launch ready='+str(len(result['modules'])-len(bad))+' fallback='+str(len(bad)),flush=True)
    if bad or result.get('error'):
        print('MOD01b rebuild: py -3.14 -B tools/convert_modules_MOD01b_v002.py --game "'+str(game)+'" --out research/mod01b_v002 --shard 1/1 --resume',flush=True)
    return ['+set','kja_modules_status',str(status),'+set','kja_modules_ini',str(Path(game)/'patches/kja_modules.ini')]

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--game',type=Path,default=batch.GAME)
    p.add_argument('--manifest',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    result=check(a.game,a.manifest);status=write_status(result,a.out);print(status)
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
