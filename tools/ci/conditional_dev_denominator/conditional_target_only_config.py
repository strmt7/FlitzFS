class Hold(ValueError): pass

def need(ok,label):
    if not ok: raise Hold(label)

def target_configure(profile,selected,mode,base):
    need(type(profile) is str and profile=="linux-native-off-conditional-target-only-python3-disabled-v1" and type(mode) is str and mode in ("legacy","block")
         and type(base) is list and all(type(x) is str for x in base),"conditional-plan-config")
    extra="-DFLITZFS_BUILD_LEGACY_MIGRATION_RESEARCH=ON" if mode=="legacy" else "-DFLITZFS_BUILD_BLOCK_RESEARCH=ON"
    need(type(selected) is list and all(type(x) is str for x in selected)
         and selected==base+[extra,"-DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE"],"conditional-plan-config")
    return True

def target_configure_controls():
    base=["-DFLITZFS_BUILD_TESTS=ON"];profile="linux-native-off-conditional-target-only-python3-disabled-v1"
    legacy=base+["-DFLITZFS_BUILD_LEGACY_MIGRATION_RESEARCH=ON","-DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE"]
    block=base+["-DFLITZFS_BUILD_BLOCK_RESEARCH=ON","-DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE"]
    need(target_configure(profile,legacy,"legacy",base) and target_configure(profile,block,"block",base),"actor-invocation")
    for p,s,m,v in ((profile,legacy[:-1],"legacy",base),
                    (profile,legacy[:-1]+["-DCMAKE_DISABLE_FIND_PACKAGE_Python3=FALSE"],"legacy",base),
                    (profile,legacy+[legacy[-1]],"legacy",base),
                    (profile,legacy[::-1],"legacy",base),
                    (profile,block,"legacy",base),
                    ("linux-native-off",legacy,"legacy",base),
                    (profile,legacy,"LEGACY",base),
                    (profile,tuple(legacy),"legacy",base),
                    (profile,legacy,"legacy",["-DFLITZFS_BUILD_TESTS=OFF"])):
        try:target_configure(p,s,m,v)
        except Hold:continue
        raise Hold("actor-invocation")
