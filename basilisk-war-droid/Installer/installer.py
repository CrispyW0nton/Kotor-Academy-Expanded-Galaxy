"""Standalone GUI and CLI entry point."""
import argparse,json,sys,threading,queue,traceback,subprocess
from pathlib import Path
from installer_core import Plan,uninstall,Conflict

BASE=Path(sys.executable).parent if getattr(sys,'frozen',False) else Path(__file__).resolve().parent/'package'

def main():
    ap=argparse.ArgumentParser(description='Basilisk War Droid installer')
    ap.add_argument('--game',type=Path);ap.add_argument('--bundle',type=Path,default=BASE/'data')
    ap.add_argument('--action',choices=['check','install','uninstall']);ap.add_argument('--report',type=Path)
    a=ap.parse_args()
    if a.action:
        if not a.game:ap.error('--game is required')
        result={'action':a.action,'game':str(a.game),'status':'failed'}
        try:
            if a.action=='uninstall':uninstall(a.game)
            else:
                p=Plan(a.game,a.bundle).build();result.update(ids=p.ids,notes=p.notes,files=len(p.files))
                if a.action=='install':result['receipt']=str(p.install())
            result['status']='passed';code=0
        except Exception as e:result['error']=str(e);print(str(e));code=1
        if a.report:a.report.write_text(json.dumps(result,indent=2))
        return code
    return gui(a.bundle)

def gui(bundle):
    import tkinter as tk
    from tkinter import ttk,filedialog,scrolledtext,messagebox
    root=tk.Tk();root.title('Basilisk War Droid — Installer');root.geometry('820x630');root.minsize(720,550)
    root.option_add('*Font','SegoeUI 10')
    box=ttk.Frame(root,padding=22);box.pack(fill='both',expand=True)
    ttk.Label(box,text='BASILISK WAR DROID',font=('Segoe UI',21,'bold')).pack(anchor='w')
    ttk.Label(box,text='Custom invasion cinematic • Allied war droid • Complete combat arsenal').pack(anchor='w',pady=(3,14))
    ttk.Label(box,text='Install after the KOTOR II Full Build. Close the game before making changes.\nYour saves, Steam Cloud settings and game executable are never modified.').pack(anchor='w')
    folder=tk.StringVar(value=r'C:\Program Files (x86)\Steam\steamapps\common\Knights of the Old Republic II')
    row=ttk.Frame(box);row.pack(fill='x',pady=15)
    ttk.Entry(row,textvariable=folder).pack(side='left',fill='x',expand=True)
    ttk.Button(row,text='Browse…',command=lambda:folder.set(filedialog.askdirectory(title='Select the folder containing swkotor2.exe') or folder.get())).pack(side='right',padx=(8,0))
    ttk.Label(box,text='Includes the required runtime loader. Launch the game with BasiliskLauncher.exe afterward.\nReplaces the invasion movie and Iziz arrival loading screen; backs up the replaced versions.',wraplength=760).pack(anchor='w',pady=(0,12))
    output=scrolledtext.ScrolledText(box,height=16,wrap='word',state='disabled');output.pack(fill='both',expand=True)
    buttons=ttk.Frame(box);buttons.pack(fill='x',pady=(14,0));messages=queue.Queue();busy=False
    controls=[]
    def log(s):messages.put(('log',str(s)))
    def work(action,game_folder):
        try:
            if action=='uninstall':uninstall(game_folder,log)
            else:
                p=Plan(game_folder,bundle,log).build()
                for note in p.notes:log('• '+note)
                if action=='install':p.install();log('Ready. Load a save before Zuka’s invasion reveal, then test departure and arrival.')
            messages.put(('done',True))
        except Exception as e:log('STOPPED: '+str(e));messages.put(('done',False))
    def start(action):
        nonlocal busy
        if busy:return
        busy=True
        for b in controls:b.configure(state='disabled')
        log('\n'+action.upper());threading.Thread(target=work,args=(action,Path(folder.get())),daemon=True).start()
    for title,action in [('Check compatibility','check'),('Install Basilisk','install'),('Restore pre-install files','uninstall')]:
        b=ttk.Button(buttons,text=title,command=lambda a=action:start(a));b.pack(side='left',padx=(0,8));controls.append(b)
    def poll():
        nonlocal busy
        while not messages.empty():
            kind,value=messages.get()
            if kind=='log':output.configure(state='normal');output.insert('end',value+'\n');output.see('end');output.configure(state='disabled')
            else:
                busy=False
                for b in controls:b.configure(state='normal')
        root.after(100,poll)
    def close():
        if busy:messagebox.showinfo('Installation in progress','Please wait for the operation to finish before closing.')
        else:root.destroy()
    root.protocol('WM_DELETE_WINDOW',close);poll();root.mainloop();return 0

if __name__=='__main__':sys.exit(main())
