# Original pure neutral fixture contract. Input strings are independently frozen exact data.
# Invoke only in a separately authorized inert parser/managed harness, never a native actor.
function Assert-LimSamePin([byte[]]$B,$Expected) {
    $Got=Get-LimPin $B
    Assert-Lim ($Got.Count -eq 4 -and $Expected.Count -eq 4) 'KAT_PIN'
    for ($i=0;$i -lt 4;$i++) {Assert-Lim ([string]$Got[$i] -ceq [string]$Expected[$i]) 'KAT_PIN'}
}
function Test-LimBytesEqual([byte[]]$A,[byte[]]$B) {
    if ($A.Length -ne $B.Length) {return $false}
    for ($i=0;$i -lt $A.Length;$i++) {if ($A[$i] -ne $B[$i]) {return $false}}
    return $true
}
function New-LimPatchedFixture([byte[]]$Base,$Row) {
    $Old=[Convert]::FromHexString($Row.old)
    $New=[Convert]::FromHexString($Row.new)
    [long]$Offset=$Row.offset
    Assert-Lim ($Offset -ge 0 -and $Offset -le ($Base.LongLength-$Old.Length)) 'KAT_PATCH'
    for ($i=0;$i -lt $Old.Length;$i++) {Assert-Lim ($Base[$Offset+$i] -eq $Old[$i]) 'KAT_PATCH'}
    $Out=[byte[]]::new($Base.Length-$Old.Length+$New.Length)
    [Array]::Copy($Base,0L,$Out,0L,$Offset)
    [Array]::Copy($New,0L,$Out,$Offset,[long]$New.Length)
    [Array]::Copy($Base,$Offset+$Old.Length,$Out,$Offset+$New.Length,$Base.LongLength-$Offset-$Old.Length)
    Assert-LimSamePin $Out $Row.pin
    return ,$Out
}
function Get-LimNeutralArchiveRole([string]$Id) {
    switch -CaseSensitive ($Id) {
        'A' {return 'KERNEL32_LIB'}
        'C' {return 'CLDAPI_LIB'}
        'R' {return 'MSVCRT'}
        default {throw 'KAT_ROLE'}
    }
}
function Test-LimExactStrings($Actual,$Expected,[string]$Reason) {
    Assert-Lim ($Actual.Count -eq $Expected.Count) $Reason
    for ($i=0;$i -lt $Expected.Count;$i++) {
        Assert-Lim ([string]$Actual[$i] -ceq [string]$Expected[$i]) $Reason
    }
}
function Get-LimSafeFailure([string]$Message) {
    if ($Message -cin @('ARCHIVE_EXTENT','ARCHIVE_NAME','ARCHIVE_PAD','ARCHIVE_SIGNATURE','COFF_HEADER','COFF_NAME','COFF_NAME_BOUNDARY','COFF_REGION','COFF_SYMBOL_EXTENT','COMMON_UNASSESSED','DEFAULTLIB_GRAMMAR','DEFAULTLIB_ROLE','DIRECTIVE_GRAMMAR','DIRECTIVE_ROLE','DIRECTIVE_SECTION','DIRECTIVE_TEXT','DIRECTORY_INDEX','DIRECTORY_OFFSET','DIRECTORY_ORDER','DIRECTORY_RELATION','DIRECTORY_SHAPE','DYNAMIC_RUNTIME','EXTERNAL_AUX','IMPORT_DLL','IMPORT_EXTENT','IMPORT_HEADER','IMPORT_NAME_TYPE_UNASSESSED','LONGNAME_BOUNDARY','LONGNAME_TERMINAL','MISMATCH_CONFLICT','RELOC_PRIMARY','STATIC_RUNTIME','WEAK_AUX','WEAK_MODE','WEAK_TAG')) {return $Message}
    return 'MANAGED_UNKNOWN'
}
function Test-LimLinkMetadataR0([string]$WireText,[string]$GraphText) {
    $Utf8=[Text.UTF8Encoding]::new($false,$true)
    $WireBytes=$Utf8.GetBytes($WireText);$GraphBytes=$Utf8.GetBytes($GraphText)
    try {
        Assert-Lim ($WireBytes.Length -eq 28583 -and (Get-LimSha $WireBytes) -ceq '1753b37d8590f74543eb5edf169450c2e1cd92df2a125d43ba8de330e6ef36df') 'KAT_WIRE'
        Assert-Lim ($GraphBytes.Length -eq 55156 -and (Get-LimSha $GraphBytes) -ceq '2f1fe4ec5d3283cc9488d3c7c3b8866fafedeab5b3128f02676fcba2f5cd54ec') 'KAT_GRAPH'
    } finally {[Array]::Clear($WireBytes,0,$WireBytes.Length);[Array]::Clear($GraphBytes,0,$GraphBytes.Length)}
    $Wire=ConvertFrom-Json -InputObject $WireText -AsHashtable -Depth 100 -NoEnumerate
    $Graph=ConvertFrom-Json -InputObject $GraphText -AsHashtable -Depth 100 -NoEnumerate
    Assert-Lim ($Wire.base.Count -eq 12 -and $Wire.cof.Count -eq 16 -and $Wire.ar.Count -eq 17 -and $Wire.dirRows.Count -eq 14 -and $Graph.Count -eq 23) 'KAT_ROSTER'
    $Bases=[Collections.Generic.Dictionary[string,byte[]]]::new([StringComparer]::Ordinal)
    $BaseIds=[string[]]@('o','o2','A','C','R','memA','memB','memCRT','memInit','cfi','kimp','dir')
    [long]$BaseBytes=0
    try {
        foreach ($Id in $BaseIds) {
            $Data=$Wire.base[$Id]
            $B=[Convert]::FromHexString($Data.hex)
            Assert-LimSamePin $B $Data.pin
            $Bases.Add($Id,$B);$BaseBytes+=$B.Length
        }
        Assert-Lim ($BaseBytes -eq 3410) 'KAT_ROSTER'
        $CoffPositive=0;$CoffRefused=0;$ArchivePositive=0;$ArchiveRefused=0
        $DirectivePositive=0;$DirectiveRefused=0;$GraphPositive=0;$GraphRefused=0
        foreach ($Id in [string[]]@('o','o2')) {
            $Result=Get-LimCoffMetadata $Bases[$Id] $true
            Assert-Lim ($Result.Sections -eq 2 -and $Result.Slots -eq 7 -and $Result.Primary -eq 6 -and $Result.Aux -eq 1 -and $Result.Relocations -eq 4 -and $Result.Coverage -ceq 'NEUTRAL_SHAPE_ONLY' -and $Result.TransitiveClosure -ceq 'UNASSESSED' -and -not $Result.LinkAdmission) 'KAT_COFF'
            Test-LimExactStrings $Result.Definitions @('wmain','OwnDefined') 'KAT_COFF'
            Test-LimExactStrings $Result.References @('CfExecute','KernelA','__imp_GetLastError') 'KAT_COFF'
            Assert-Lim ($Result.Weak.Count -eq 1 -and $Result.Weak[0].Name -ceq 'WeakAlias' -and $Result.Weak[0].Target -ceq 'KernelA' -and $Result.Weak[0].Mode -eq 3) 'KAT_COFF'
            Assert-Lim ($Result.Directive.Tokens -eq 4 -and $Result.Directive.MscVersion -eq 1952 -and -not $Result.Directive.LinkAdmission) 'KAT_COFF'
            Test-LimExactStrings $Result.Directive.Libraries @(0,0,0,0,1,0,0,0) 'KAT_COFF'
            Test-LimExactStrings $Result.Directive.Mismatches @(1,1,1) 'KAT_COFF'
            Assert-LimSamePin $Bases[$Id] $Wire.base[$Id].pin
            $CoffPositive++
        }
        foreach ($Row in $Wire.cof) {
            $Bytes=New-LimPatchedFixture $Bases[$Row.base] $Row
            try {
                $Failure='OK'
                try {$null=Get-LimCoffMetadata $Bytes $true} catch {$Failure=Get-LimSafeFailure $_.Exception.Message}
                Assert-Lim ($Failure -ceq $Row.reason) ("KAT_COFF_"+$Row.name+'_'+$Failure)
                Assert-LimSamePin $Bytes $Row.pin
                $CoffRefused++
            } finally {[Array]::Clear($Bytes,0,$Bytes.Length)}
        }
        foreach ($Id in [string[]]@('A','C','R')) {
            $Result=Get-LimArchiveMetadata $Bases[$Id] (Get-LimNeutralArchiveRole $Id)
            $Witness=$Wire.base[$Id]
            $MemberCount=$Witness.members+2+[int]($null -ne $Witness.ln)
            Assert-Lim ($Result.Members -eq $MemberCount -and $Result.Objects -eq $Witness.members -and $Result.Pads -eq $Witness.pads -and $Result.DirectoryRows -eq $Witness.rows -and -not $Result.LinkAdmission -and $Result.TransitiveClosure -ceq 'UNASSESSED') 'KAT_ARCHIVE'
            Test-LimExactStrings $Result.Offsets $Witness.off 'KAT_ARCHIVE'
            if ($Id -ceq 'A') {$MemberIds=[string[]]@('memA','memB','kimp')}
            elseif ($Id -ceq 'C') {$MemberIds=[string[]]@('cfi')}
            else {$MemberIds=[string[]]@('memCRT','memInit')}
            Assert-Lim ($MemberIds.Count -eq $Witness.off.Count) 'KAT_ARCHIVE'
            for ($i=0;$i -lt $MemberIds.Count;$i++) {
                $B=$Bases[$MemberIds[$i]]
                $Slice=Copy-LimBytes $Bases[$Id] ($Witness.off[$i]+60) $B.Length 'KAT_ARCHIVE'
                try {Assert-Lim (Test-LimBytesEqual $B $Slice) 'KAT_ARCHIVE'}
                finally {[Array]::Clear($Slice,0,$Slice.Length)}
            }
            Assert-LimSamePin $Bases[$Id] $Witness.pin
            $ArchivePositive++
        }
        foreach ($Row in $Wire.ar) {
            $Bytes=New-LimPatchedFixture $Bases[$Row.base] $Row
            try {
                $Failure='OK'
                try {$null=Get-LimArchiveMetadata $Bytes (Get-LimNeutralArchiveRole $Row.base)} catch {$Failure=Get-LimSafeFailure $_.Exception.Message}
                Assert-Lim ($Failure -ceq $Row.reason) ("KAT_ARCHIVE_"+$Row.name+'_'+$Failure)
                Assert-LimSamePin $Bytes $Row.pin
                $ArchiveRefused++
            } finally {[Array]::Clear($Bytes,0,$Bytes.Length)}
        }
        foreach ($Row in $Wire.dirRows) {
            $Bytes=[Convert]::FromHexString($Row.hex)
            try {
                Assert-LimSamePin $Bytes $Row.pin
                $Failure='OK';$Result=$null
                try {$Result=Get-LimDirectiveSummary $Bytes $true} catch {$Failure=Get-LimSafeFailure $_.Exception.Message}
                Assert-Lim ($Failure -ceq $Row.reason) ("KAT_DIRECTIVE_"+$Row.name+'_'+$Failure)
                if ($Failure -ceq 'OK') {
                    Assert-Lim ($null -ne $Result -and $Result.Tokens -eq 4 -and $Result.MscVersion -eq 1952 -and -not $Result.LinkAdmission) 'KAT_DIRECTIVE'
                    Test-LimExactStrings $Result.Libraries @(0,0,0,0,1,0,0,0) 'KAT_DIRECTIVE'
                    Test-LimExactStrings $Result.Mismatches @(1,1,1) 'KAT_DIRECTIVE'
                    $DirectivePositive++
                } else {$DirectiveRefused++}
                Assert-LimSamePin $Bytes $Row.pin
            } finally {[Array]::Clear($Bytes,0,$Bytes.Length)}
        }
        foreach ($Row in $Graph) {
            $Result=Get-LimGraphMetadata $Row.input
            Assert-Lim ($Result.reason -ceq $Row.expected.reason -and -not $Result.linkAdmission -and -not $Row.expected.linkAdmission) ("KAT_GRAPH_"+$Row.name+'_'+$Result.reason)
            if ($Result.reason -ceq 'METADATA_COVERED') {
                Test-LimExactStrings $Result.selected $Row.expected.selected 'KAT_GRAPH'
                Test-LimExactStrings $Result.canonical $Row.expected.canonical 'KAT_GRAPH'
                Assert-Lim ($Result.defined -eq $Row.expected.defined -and $Result.requested -eq $Row.expected.requested -and $Result.edges.Count -eq $Row.expected.edges.Count) 'KAT_GRAPH'
                for ($i=0;$i -lt $Result.edges.Count;$i++) {
                    Assert-Lim ($Result.edges[$i].request -ceq $Row.expected.edges[$i].request -and $Result.edges[$i].role -ceq $Row.expected.edges[$i].role -and $Result.edges[$i].member -eq $Row.expected.edges[$i].member) 'KAT_GRAPH'
                }
                $GraphPositive++
            } else {$GraphRefused++}
        }
        foreach ($Id in $BaseIds) {Assert-LimSamePin $Bases[$Id] $Wire.base[$Id].pin}
        Assert-Lim ($CoffPositive -eq 2 -and $CoffRefused -eq 16 -and $ArchivePositive -eq 3 -and $ArchiveRefused -eq 17 -and $DirectivePositive -eq 2 -and $DirectiveRefused -eq 12 -and $GraphPositive -eq 2 -and $GraphRefused -eq 21) 'KAT_ROSTER'
        Write-Output 'FLITZ_FS_CFAPI_LINK_INPUT_METADATA_R0_PURE PASS coff=2/16 archive=3/17 directive=2/12 graph=2/21 bases=12 bytes=3410 positive=9 refused=66 linkAdmission=NO native=NO raw=NO'
    } finally {
        foreach ($B in $Bases.Values) {[Array]::Clear($B,0,$B.Length)}
        $Bases.Clear()
    }
}
