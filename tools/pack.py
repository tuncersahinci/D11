"""Puts what the compiler made into the shapes each system wants, and zips it: build/DD11.vst3 (all systems in one), the programs, build/*.zip. build.sh runs this."""
import os,struct,zipfile,shutil
R=os.path.dirname(os.path.abspath(__file__))+'/../'; B=R+'build/'; W=B+'work/'; VERSION='1.1.0'
def put(p,data): os.makedirs(os.path.dirname(p),exist_ok=True); open(p,'wb').write(data)
def get(p): return open(p,'rb').read()
def fat(arm,intel):      # one file for Apple and Intel chips
    at=1<<14; head=struct.pack('>2I',0xCAFEBABE,2); body=b''
    for cpu,sub,d in ((0x01000007,3,intel),(0x0100000C,0,arm)): head+=struct.pack('>5I',cpu,sub,at,len(d),14); body+=d+bytes(-len(d)%(1<<14)); at=(1<<14)+len(body)
    return head+bytes((1<<14)-len(head))+body
def plist(kind,name,**more):
    q=dict(CFBundleDevelopmentRegion='en',CFBundleExecutable='DD11',CFBundleIdentifier='synth.dd11.'+kind,CFBundleInfoDictionaryVersion='6.0',CFBundleName=name,CFBundlePackageType='APPL' if kind=='program' else 'BNDL',CFBundleShortVersionString=VERSION,CFBundleVersion=VERSION,LSMinimumSystemVersion='11.0',**more)
    return ('<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n<plist version="1.0"><dict>\n'+''.join(f'<key>{k}</key>{"<true/>" if v is True else f"<string>{v}</string>"}\n' for k,v in q.items())+'</dict></plist>\n').encode()
V=B+'DD11.vst3/Contents/'; A=B+'DD11 Synth.app/Contents/'
put(V+'x86_64-win/DD11.vst3',get(W+'DD11.dll')); put(V+'x86_64-linux/DD11.so',get(W+'l/DD11.so')); put(V+'MacOS/DD11',fat(get(W+'a/DD11'),get(W+'x/DD11'))); put(V+'Info.plist',plist('plugin','DD11')); put(V+'PkgInfo',b'BNDL????')
put(B+'DD11 Synth.exe',get(W+'DD11.exe')); put(A+'MacOS/DD11',fat(get(W+'a/program'),get(W+'x/program'))); put(A+'Info.plist',plist('program','DD11 Synth',CFBundleIconFile='icon',NSHighResolutionCapable=True,NSPrincipalClass='NSApplication')); put(A+'Resources/icon.icns',get(R+'res/icon.icns')); put(A+'PkgInfo',b'APPL????')
XATTR='macOS blocks downloaded programs that are not signed with an Apple developer account. To allow just these two, open Terminal and run:\n\n    xattr -cr "/Applications/DD11 Synth.app" ~/Library/Audio/Plug-Ins/VST3/DD11.vst3\n'
HOW={'Windows':'Plugin: copy the folder DD11.vst3 to C:\\Program Files\\Common Files\\VST3, then let your music program scan for plugins again.\n\nProgram: start DD11 Synth.exe from anywhere. Windows may warn that it does not know the program, because it is not signed: More info, Run anyway.\n',
     'Mac':'Program: put DD11 Synth.app into Applications.\n\nPlugin: copy DD11.vst3 to ~/Library/Audio/Plug-Ins/VST3 (in Finder: Go, Go to Folder), then let your music program scan for plugins again.\n\n'+XATTR,
     'Linux':'Plugin: copy the folder DD11.vst3 to ~/.vst3, then let your music program scan for plugins again. Needs X11 or XWayland.\n'}
END='\nPlaying: click TYPE and play with the computer keyboard, - and + change the octave, Ctrl+Z takes back the last change.\n'
LICENCES=open(R+'LICENSE',encoding='utf8').read()+'\n\nDD11 Synth uses the VST 3 plugin interfaces by Steinberg:\n\n'+open(R+'vst3/pluginterfaces/LICENSE.txt',encoding='utf8').read()
for f in ('MacOS/DD11','x86_64-win/DD11.vst3','x86_64-linux/DD11.so'): assert not any(w in get(V+f) for w in (b'/Users/',b'\\Users\\')),'a folder of this computer is written in '+f
def pack(name,*tops):
    with zipfile.ZipFile(B+name,'w',zipfile.ZIP_DEFLATED) as z:
        for t,x in (('README.txt','DD11 Synth '+VERSION+'\n\n'+HOW[name[5:-4]]+END),('LICENCES.txt',LICENCES)): z.writestr(zipfile.ZipInfo(t,(2026,1,1,0,0,0)),x.replace('\n','\r\n') if 'Win' in name else x)
        for t in tops:
            for d,_,fs in (os.walk(B+t) if os.path.isdir(B+t) else [(B,0,[t])]):
                for f in fs: p=os.path.join(d,f); i=zipfile.ZipInfo(os.path.relpath(p,B).replace('\\','/'),(2026,1,1,0,0,0)); i.create_system=3; i.external_attr=(0o100755 if '/MacOS/' in i.filename or f.endswith(('.exe','.so')) else 0o100644)<<16; i.compress_type=zipfile.ZIP_DEFLATED; z.writestr(i,get(p))
    print(f'{name:22s}{os.path.getsize(B+name)//1024:5d} KB')
pack('DD11-Mac.zip','DD11.vst3','DD11 Synth.app'); pack('DD11-Windows.zip','DD11.vst3','DD11 Synth.exe'); pack('DD11-Linux.zip','DD11.vst3')
