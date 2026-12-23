"""Run with the two user-supplied ZIPs as arguments. No extraction required."""
import re,struct,sys,zipfile
with zipfile.ZipFile(sys.argv[1]) as lib, zipfile.ZipFile(sys.argv[2]) as addr:
    assert lib.comment.decode()=='5bf0ee911e9a4218638617271940cc4103a52e97'
    def read(path):
        return lib.read('commonlibf4-main/include/'+path).decode()
    ids=read('RE/IDs.h')
    header=read('RE/A/ActorEquipManager.h')
    assert 'RUNTIME_LATEST = RUNTIME_1_11_240' in read('F4SE/Version.h')
    raw=addr.read(next(p for p in addr.namelist() if p.endswith('/version-1-11-240-0.bin')))
    assert len(raw)==8+16*struct.unpack_from('<Q',raw)[0]
    table=dict(struct.iter_unpack('<QQ',raw[8:]))
    for group,names in [('ActorEquipManager',['CanEquip','EquipObject']),('BGSInventoryInterface',['Singleton','RequestInventoryItem']),('TESDataHandler',['Singleton']),('TESForm',['AllForms','AllFormsMapLock'])]:
        block=ids.split('namespace '+group+'\n')[1].split('\n\t}')[0]
        for name in names:
            key=int(re.search(r'ID '+name+r'\{ (\d+) \}',block)[1])
            assert table[key]>0
            if group=='ActorEquipManager':
                assert 'ID::ActorEquipManager::'+name in header
            print(group+'::'+name,key,hex(table[key]))
