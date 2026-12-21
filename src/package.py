from pathlib import Path
import ctypes as c,os,subprocess,uuid,sys
root=Path(__file__).resolve().parent
os.chdir(root)
msi=c.WinDLL("msi")
def check(status, *label):
    if status: raise RuntimeError(status,*label)
def out(call,*args):
    h=c.c_uint()
    check(call(*args,c.byref(h)),call.__name__,*args)
    return h.value
def close(h):msi.MsiCloseHandle(h)
def guid(label):return '{'+str(uuid.uuid5(uuid.NAMESPACE_URL,'WindowPinMenu-3CA3E7AF-'+label)).upper()+'}'
def fresh():return '{'+str(uuid.uuid4()).upper()+'}'
def write(p,txt):
    Path(p).write_bytes(txt.strip('\n').replace('\n','\r\n').encode('cp936')+b'\r\n')
product=guid('@VERSION@')
name='WindowPinMenu-@DISPLAY@-x64.msi'
files=['WindowPinMenu.exe','WindowLayers.exe']
write("payload.ddf",'''.option explicit
.Set CabinetNameTemplate=payload.cab
.Set DiskDirectoryTemplate=.
.Set CompressionType=MSZIP
.Set Cabinet=ON
.Set Compress=ON
.Set MaxDiskSize=0
WindowPinMenu.exe HostFile
WindowLayers.exe UiFile
''')
subprocess.run(['makecab.exe','/F','payload.ddf'],check=True)
db=out(msi.MsiOpenDatabaseW,str(root/name),c.c_void_p(3))
def tab(name,cols,types,keys,rows):
    content=[cols.split(),types.split(),[name]+keys.split()]+list(rows)
    assert all(len(row)==len(content[0]) for row in content[3:]),name
    write(name+'.idt','\n'.join('\t'.join(str(x) for x in row) for row in content))
    check(msi.MsiDatabaseImportW(db,str(root),name+'.idt'),name)
Path("cp.idt").write_bytes(b"\r\n\r\n936\t_ForceCodepage\r\n")
check(msi.MsiDatabaseImportW(db,str(root),"cp.idt"),'codepage')
tab('Property','Property Value','s72 l0','Property',[
('ProductName','窗口置顶'),('ProductCode',product),('ProductVersion','@VERSION@'),('UpgradeCode',guid('upgrade')),
('Manufacturer','WindowPinMenu'),('ProductLanguage',2052),('INSTALLLEVEL',1),('LIMITUI',1),('ARPNOMODIFY',1),
('SecureCustomProperties','OLDERPRODUCTS;NEWERPRODUCTS;LEGACYLINKS'),
('ARPCOMMENTS','在标题栏菜单或窗口管理面板中置顶和排列窗口。'),('ARPPRODUCTICON','PinIcon.ico')])
tab('Upgrade','UpgradeCode VersionMin VersionMax Language Attributes Remove ActionProperty',
    's38 S20 S20 S255 i4 S255 s72','UpgradeCode VersionMin VersionMax Language Attributes',[
    (guid('upgrade'),'','@VERSION@','',0,'','OLDERPRODUCTS'),
    (guid('upgrade'),'','2.1.1','',2,'','LEGACYLINKS'),
    (guid('upgrade'),'@VERSION@','','',2,'','NEWERPRODUCTS')])
tab('LaunchCondition','Condition Description','s255 l255','Condition',[
    ('Installed OR (VersionNT64 AND WindowsBuild >= 9600)','请在 64 位 Windows 10 或 Windows 11 上安装。'),
    ('Installed OR NOT NEWERPRODUCTS','已安装更新版本，请使用对应版本的安装包修复。')])
tab('Directory','Directory Directory_Parent DefaultDir','s72 S72 l255','Directory',[
('TARGETDIR','','SourceDir'),('LocalAppDataFolder','TARGETDIR','.'),('ProgramsDir','LocalAppDataFolder','Programs'),
('INSTALLDIR','ProgramsDir','WINPIN2|WindowPinMenu-2'),('DesktopFolder','TARGETDIR','.'),('StartupFolder','TARGETDIR','.')])
tab('Component','Component ComponentId Directory_ Attributes Condition KeyPath','s72 S38 s72 i2 S255 S72','Component',[
('Host',guid('host'),'INSTALLDIR',256,'','HostFile'),('UI',guid('panel'),'INSTALLDIR',256,'','UiFile'),
('Links',guid('links'),'INSTALLDIR',260,'','UserReg')])
tab('Feature','Feature Feature_Parent Title Description Display Level Directory_ Attributes','s38 S38 L64 L255 I2 i2 S72 i2','Feature',[
('App','','窗口置顶','窗口管理面板与置顶菜单',1,1,'INSTALLDIR',0)])
tab('FeatureComponents','Feature_ Component_','s38 s72','Feature_ Component_', [('App',s) for s in ['Host','UI','Links']])
tab('File','File Component_ FileName FileSize Version Language Attributes Sequence','s72 s72 l255 i4 S72 S20 I2 i2','File',[
('HostFile','Host','PINHOST.EXE|WindowPinMenu.exe',Path(files[0]).stat().st_size,'@VERSION@.0','2052',512,1),
('UiFile','UI','PINPANEL.EXE|WindowLayers.exe',Path(files[1]).stat().st_size,'@VERSION@.0','',512,2)])
reg_key = r'Software\WindowPinMenu\2.0'
desktop_name = 'WinPinMenu'
# The tray app still owns the original startup shortcut independently.
startup_name = '窗口置顶 2.0 - WindowPinMenu.lnk'
tab('Registry','Registry Root Key Name Value Component_','s72 i2 l255 L255 L0 s72','Registry',[
('UserReg',1,reg_key,'InstallLocation','[INSTALLDIR]','Links')])
tab('Media','DiskId LastSequence DiskPrompt Cabinet VolumeLabel Source','i2 i4 L64 S255 S32 S72','DiskId',[(1,2,'','#payload.cab','','')])
tab('Shortcut','Shortcut Directory_ Name Component_ Target Arguments Description Hotkey Icon_ IconIndex ShowCmd WkDir',
's72 s72 l128 s72 s72 S255 L255 I2 S72 I2 I2 S72','Shortcut',[
('DesktopLink','DesktopFolder','WINPIN|'+desktop_name,'Links','[#UiFile]','','打开窗口管理面板','','PinIcon.ico',0,1,'INSTALLDIR')])
tab('RemoveFile','FileKey Component_ FileName DirProperty InstallMode','s72 s72 L255 s72 i2','FileKey',[
('LegacyDesktopLink','Links','WINPIN2.LNK|窗口置顶 2.0.lnk','LegacyDesktopDir',1),
('StartupLink','Links','WPINLOG.LNK|'+startup_name,'StartupFolder',2),
('RemoveDir','Host','','INSTALLDIR',2)])
# A plain second /i has no feature selection. Request repair before costing,
# leaving explicit maintenance, upgrades and uninstalls alone.
tab('CustomAction','Action Type Source Target','s72 i2 S72 L255','Action',[
    ('LocateLegacyDesktop',51,'LegacyDesktopDir','[DesktopFolder]'),
    ('RepairMode',51,'REINSTALLMODE','pus'),
    ('RepairInstalled',51,'REINSTALL','ALL')])
tab('AppSearch','Property Signature_','s72 s72','Property Signature_',[
    ('RegisteredLocation','LocationValue'),
    ('DesktopLinkFound','PanelShortcut')])
tab('RegLocator','Signature_ Root Key Name Type','s72 i2 s255 S255 I2','Signature_',[
    ('LocationValue',1,reg_key,'InstallLocation',18)])
tab('Signature','Signature FileName MinVersion MaxVersion MinSize MaxSize MinDate MaxDate Languages',
    's72 s255 S20 S20 I4 I4 I4 I4 S255','Signature',[
    ('PanelShortcut',desktop_name+'.lnk','','',1,'','','','')])
tab('DrLocator','Signature_ Parent Path Depth','s72 S72 L255 I2','Signature_',[
    ('PanelShortcut','','[DesktopFolder]',0)])
repeat_install = ('Installed AND ACTION="INSTALL" AND NOT (REMOVE OR REINSTALL OR ADDLOCAL '
                  'OR ADDSOURCE OR ADDDEFAULT OR ADVERTISE OR UPGRADINGPRODUCTCODE OR PATCH)')
conditions = {
    # Only migrations from a version with the old name can remove that file.
    'LocateLegacyDesktop': 'LEGACYLINKS AND OLDERPRODUCTS AND NOT Installed',
    'AppSearch': repeat_install,
    'RepairMode': repeat_install + ' AND NOT REINSTALLMODE',
    'RepairInstalled': repeat_install,
    'WriteRegistryValues': 'NOT (RegisteredLocation ~= INSTALLDIR)',
    'CreateShortcuts': 'NOT DesktopLinkFound',
    'RemoveShortcuts': 'NOT DesktopLinkFound OR REMOVE',
    'RemoveExistingProducts': 'OLDERPRODUCTS AND NOT Installed',
}
seq='''FindRelatedProducts 25
LaunchConditions 100
AppSearch 400
RepairMode 690
RepairInstalled 700
CostInitialize 800
FileCost 900
CostFinalize 1000
LocateLegacyDesktop 1100
InstallValidate 1400
InstallInitialize 1500
ProcessComponents 1600
UnpublishFeatures 1800
RemoveRegistryValues 2600
RemoveShortcuts 3200
RemoveFiles 3500
RemoveFolders 3600
CreateFolders 3700
InstallFiles 4000
CreateShortcuts 4500
WriteRegistryValues 5000
RegisterUser 6000
RegisterProduct 6100
PublishFeatures 6300
PublishProduct 6400
InstallExecute 6500
RemoveExistingProducts 6550
InstallFinalize 6600'''
tab("InstallExecuteSequence","Action Condition Sequence","s72 S255 I2","Action",[(a,conditions.get(a,''),i) for a,i in (x.split() for x in seq.splitlines())])
tab("AdminExecuteSequence","Action Condition Sequence","s72 S255 I2","Action",[(a,'',i) for a,i in [('CostInitialize',800),('FileCost',900),('CostFinalize',1000),('InstallValidate',1400),('InstallInitialize',1500),('InstallAdminPackage',3900),('InstallFiles',4000),('InstallFinalize',6600)]])
def query(sql,rec=0):
    v=out(msi.MsiDatabaseOpenViewW,db,sql)
    check(msi.MsiViewExecute(v,rec),sql)
    close(v)
query("CREATE TABLE " + chr(96)+"Icon"+chr(96)+" ("+chr(96)+"Name"+chr(96)+" CHAR(72) NOT NULL, "+chr(96)+"Data"+chr(96)+" OBJECT NOT NULL PRIMARY KEY "+chr(96)+"Name"+chr(96)+")")
for table,field,key,filename in [('Icon','Data','PinIcon.ico','WindowPinMenu.ico'),('_Streams','Data','payload.cab','payload.cab')]:
    r=msi.MsiCreateRecord(2)
    check(msi.MsiRecordSetStringW(r,1,key))
    check(msi.MsiRecordSetStreamW(r,2,str(root/filename)))
    query(f'INSERT INTO [{table}] ([Name],[{field}]) VALUES (?,?)'.replace('[',chr(96)).replace(']',chr(96)),r)
    close(r)
summ=out(msi.MsiGetSummaryInformationW,db,None,18)
for k,val in [(1,936),(2,'Installation Database'),(3,'WindowPinMenu @DISPLAY@'),(4,'WindowPinMenu'),(5,'Installer'),(7,'x64;2052'),(9,fresh()),(14,500),(15,10),(18,'Windows Installer'),(19,2)]:
    check(msi.MsiSummaryInfoSetPropertyW(summ,k,2 if k==1 else 3 if isinstance(val,int) else 30,val if isinstance(val,int) else 0,None,None if isinstance(val,int) else val),k)
check(msi.MsiSummaryInfoPersist(summ))
close(summ)
check(msi.MsiDatabaseCommit(db));close(db)
print(product,Path(name).stat().st_size)
