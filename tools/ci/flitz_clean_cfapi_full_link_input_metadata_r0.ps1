# Original pure CFAPI link-input metadata R0. Invented bytes and abstract records only.
# No file, stock, process, linker, loader, device, provider, or product authority.
function Assert-Lim([bool]$Good,[string]$Reason) {
    if (-not $Good) { throw $Reason }
}
function Read-LimLe([byte[]]$B,[long]$At,[int]$Width,[string]$Reason) {
    Assert-Lim ($Width -in @(1,2,4) -and $At -ge 0 -and $At -le ($B.LongLength-$Width)) $Reason
    [long]$Value=0
    for ($i=$Width-1; $i -ge 0; $i--) { $Value=$Value*256L+$B[$At+$i] }
    return $Value
}
function Read-LimBe32([byte[]]$B,[long]$At,[string]$Reason) {
    Assert-Lim ($At -ge 0 -and $At -le ($B.LongLength-4)) $Reason
    [long]$Value=0
    for ($i=0; $i -lt 4; $i++) { $Value=$Value*256L+$B[$At+$i] }
    return $Value
}
function Copy-LimBytes([byte[]]$B,[long]$At,[long]$Count,[string]$Reason) {
    Assert-Lim ($Count -ge 0 -and $Count -le 16777216L -and $At -ge 0 -and $At -le ($B.LongLength-$Count)) $Reason
    $Out=[byte[]]::new([int]$Count)
    [Array]::Copy($B,$At,$Out,0L,$Count)
    return ,$Out
}
function Get-LimSha([byte[]]$B) {
    return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($B)).ToLowerInvariant()
}
function Get-LimPin([byte[]]$B) {
    $Prefix=[Text.Encoding]::ASCII.GetBytes(('blob '+$B.LongLength+[char]0))
    $Body=[byte[]]::new($Prefix.Length+$B.Length)
    try {
        [Array]::Copy($Prefix,0,$Body,0,$Prefix.Length)
        [Array]::Copy($B,0,$Body,$Prefix.Length,$B.Length)
        return ,@($B.LongLength,(Get-LimSha $B),[Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($Body)).ToLowerInvariant(),(Get-LimSha $Body))
    } finally { [Array]::Clear($Body,0,$Body.Length) }
}
function Test-LimString([string]$A,[string]$B) {
    return [string]::Equals($A,$B,[StringComparison]::Ordinal)
}
function Get-LimAscii([byte[]]$B,[long]$At,[long]$Count,[bool]$Spaces,[string]$Reason) {
    Assert-Lim ($Count -gt 0 -and $Count -le 65536 -and $At -ge 0 -and $At -le ($B.LongLength-$Count)) $Reason
    $Floor=if ($Spaces) {32} else {33}
    for ($i=0L; $i -lt $Count; $i++) { Assert-Lim ($B[$At+$i] -ge $Floor -and $B[$At+$i] -le 126) $Reason }
    return [Text.Encoding]::ASCII.GetString($B,[int]$At,[int]$Count)
}
function Read-LimName([byte[]]$B,[long]$At,[long]$End,[string]$Reason) {
    Assert-Lim ($At -ge 0 -and $At -lt $End -and $End -le $B.LongLength) $Reason
    $P=$At
    while ($P -lt $End -and $B[$P] -ne 0) {
        Assert-Lim (($P-$At) -lt 1024 -and $B[$P] -ge 33 -and $B[$P] -le 126) $Reason
        $P++
    }
    Assert-Lim ($P -gt $At -and $P -lt $End) $Reason
    return [pscustomobject]@{Name=[Text.Encoding]::ASCII.GetString($B,[int]$At,[int]($P-$At));Next=$P+1}
}
function Read-LimCoffName([byte[]]$B,[long]$At,[long]$Strings,[long]$End,[bool]$Section) {
    Assert-Lim ($At -ge 0 -and $At -le ($B.LongLength-8)) 'COFF_NAME'
    if ($Section -and $B[$At] -eq 47) {
        $Len=0
        while ($Len -lt 8 -and $B[$At+$Len] -ne 0) { $Len++ }
        $Text=Get-LimAscii $B $At $Len $false 'COFF_NAME'
        Assert-Lim ($Text -cmatch '^/[0-9]{1,7}$') 'COFF_NAME'
        [long]$Offset=($Text.Substring(1))
    } elseif (-not $Section -and (Read-LimLe $B $At 4 'COFF_NAME') -eq 0) {
        [long]$Offset=Read-LimLe $B ($At+4) 4 'COFF_NAME'
    } else {
        $Len=0
        while ($Len -lt 8 -and $B[$At+$Len] -ne 0) { $Len++ }
        Assert-Lim ($Len -gt 0) 'COFF_NAME'
        for ($i=$Len; $i -lt 8; $i++) { Assert-Lim ($B[$At+$i] -eq 0) 'COFF_NAME' }
        return (Get-LimAscii $B $At $Len $false 'COFF_NAME')
    }
    Assert-Lim ($Offset -ge 4 -and $Offset -lt ($End-$Strings)) 'COFF_NAME'
    Assert-Lim ($Offset -eq 4 -or $B[$Strings+$Offset-1] -eq 0) 'COFF_NAME_BOUNDARY'
    $Name=Read-LimName $B ($Strings+$Offset) $End 'COFF_NAME'
    return $Name.Name
}
function Get-LimSorted([string[]]$Names) {
    $Out=[string[]]$Names.Clone()
    [Array]::Sort([Array]$Out,[Collections.IComparer][StringComparer]::Ordinal)
    return ,$Out
}
function Get-LimLibraryNames {
    return ,([string[]]@('cldapi','kernel32','advapi32','oldnames','msvcrt','msvcprt','vcruntime','ucrt'))
}
function Get-LimDirectiveSummary([byte[]]$B,[bool]$RequireMsvcrt) {
    Assert-Lim ($null -ne $B -and $B.Length -ge 1 -and $B.Length -le 65536) 'DIRECTIVE_EXTENT'
    $Start=0
    if ($B.Length -ge 3 -and $B[0] -eq 239 -and $B[1] -eq 187 -and $B[2] -eq 191) { $Start=3 }
    Assert-Lim ($Start -lt $B.Length) 'DIRECTIVE_TEXT'
    for ($i=$Start; $i -lt $B.Length; $i++) {
        Assert-Lim ($B[$i] -eq 9 -or ($B[$i] -ge 32 -and $B[$i] -le 126)) 'DIRECTIVE_TEXT'
    }
    $Libs=Get-LimLibraryNames
    $Static=[string[]]@('libcmt','libcpmt','libvcruntime','libucrt','libcmtd','libcpmtd','libvcruntimed','libucrtd')
    $Counts=[int[]]::new($Libs.Length)
    $Mismatch=[int[]]::new(3)
    $Keys=[string[]]@('_MSC_VER','_ITERATOR_DEBUG_LEVEL','RuntimeLibrary')
    $Msc=0;$Tokens=0;$Pos=$Start
    while ($Pos -lt $B.Length) {
        if ($B[$Pos] -in @(9,32)) { $Pos++;continue }
        $End=$Pos
        while ($End -lt $B.Length -and $B[$End] -notin @(9,32)) {
            Assert-Lim (($End-$Pos) -lt 256) 'DIRECTIVE_TOKEN_EXTENT'
            $End++
        }
        Assert-Lim ($Tokens -lt 256) 'DIRECTIVE_TOKEN_COUNT'
        $Tokens++
        $Word=[Text.Encoding]::ASCII.GetString($B,$Pos,$End-$Pos)
        $Pos=$End
        $Parsed=[regex]::Match($Word,'\A[-/]([A-Za-z]+):(?:"([^" ]+)"|([^" ]+))\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        Assert-Lim $Parsed.Success 'DIRECTIVE_GRAMMAR'
        $Option=$Parsed.Groups[1].Value.ToUpperInvariant()
        $Value=if ($Parsed.Groups[2].Success) {$Parsed.Groups[2].Value} else {$Parsed.Groups[3].Value}
        if ($Option -ceq 'DEFAULTLIB') {
            Assert-Lim ($Value -cmatch '\A[A-Za-z0-9_]+(?:\.[Ll][Ii][Bb])?\z') 'DEFAULTLIB_GRAMMAR'
            $Name=$Value.ToLowerInvariant()
            if ($Name.EndsWith('.lib',[StringComparison]::Ordinal)) {$Name=$Name.Substring(0,$Name.Length-4)}
            Assert-Lim ($Name -cnotin $Static) 'STATIC_RUNTIME'
            $Index=-1
            for ($i=0;$i -lt $Libs.Length;$i++) {if ($Libs[$i] -ceq $Name) {$Index=$i;break}}
            Assert-Lim ($Index -ge 0) 'DEFAULTLIB_ROLE'
            $Counts[$Index]++
        } elseif ($Option -ceq 'FAILIFMISMATCH') {
            $Equal=$Value.IndexOf('=')
            Assert-Lim ($Equal -gt 0 -and $Equal -eq $Value.LastIndexOf('=')) 'MISMATCH_GRAMMAR'
            $Key=$Value.Substring(0,$Equal);$Datum=$Value.Substring($Equal+1)
            $Index=-1
            for ($i=0;$i -lt $Keys.Length;$i++) {if ($Keys[$i] -ceq $Key) {$Index=$i;break}}
            Assert-Lim ($Index -ge 0) 'MISMATCH_ROLE'
            if ($Index -eq 0) {
                Assert-Lim ($Datum -cmatch '\A19[0-9]{2}\z') 'MSC_VERSION_SHAPE'
                $Version=[int]::Parse($Datum,[Globalization.CultureInfo]::InvariantCulture)
                Assert-Lim ($Msc -eq 0 -or $Msc -eq $Version) 'MISMATCH_CONFLICT'
                $Msc=$Version
            } elseif ($Index -eq 1) { Assert-Lim ($Datum -ceq '0') 'ITERATOR_RUNTIME' }
            else { Assert-Lim ($Datum -ceq 'MD_DynamicRelease') 'DYNAMIC_RUNTIME' }
            $Mismatch[$Index]++
        } else { throw 'DIRECTIVE_ROLE' }
    }
    if ($RequireMsvcrt) { Assert-Lim ($Counts[4] -gt 0) 'MSVCRT_REQUIRED' }
    $Sum=0
    foreach ($N in $Counts) {$Sum+=$N}
    foreach ($N in $Mismatch) {$Sum+=$N}
    Assert-Lim ($Sum -eq $Tokens) 'DIRECTIVE_CONSERVATION'
    return [pscustomobject]@{Tokens=$Tokens;Libraries=$Counts;Mismatches=$Mismatch;MscVersion=$Msc;LinkAdmission=$false}
}
function Add-LimRegion($Regions,[long]$At,[long]$Count,[long]$Floor,[long]$End) {
    Assert-Lim ($Count -gt 0 -and $At -ge $Floor -and $At -le ($End-$Count)) 'COFF_REGION'
    $Regions.Add([pscustomobject]@{At=$At;End=$At+$Count})
}
function Get-LimCoffMetadata([byte[]]$B,[bool]$RequireDirectives) {
    Assert-Lim ($null -ne $B -and $B.Length -ge 60 -and $B.Length -le 16777216) 'COFF_HEADER'
    $Machine=Read-LimLe $B 0 2 'COFF_HEADER';$Sections=Read-LimLe $B 2 2 'COFF_HEADER'
    Assert-Lim ($Machine -eq 0x8664 -and $Sections -ge 1 -and $Sections -le 4096 -and (Read-LimLe $B 16 2 'COFF_HEADER') -eq 0) 'COFF_HEADER'
    [long]$HeaderEnd=20L+40L*$Sections
    $SymbolStart=Read-LimLe $B 8 4 'COFF_SYMBOL_EXTENT';$Slots=Read-LimLe $B 12 4 'COFF_SYMBOL_EXTENT'
    Assert-Lim ($HeaderEnd -le $B.LongLength -and $Slots -gt 0 -and $Slots -le 262144 -and $SymbolStart -ge $HeaderEnd -and $SymbolStart -le ($B.LongLength-18L*$Slots-4)) 'COFF_SYMBOL_EXTENT'
    $Strings=$SymbolStart+18L*$Slots
    $StringSize=Read-LimLe $B $Strings 4 'COFF_STRING_EXTENT'
    Assert-Lim ($StringSize -ge 4 -and $StringSize -eq ($B.LongLength-$Strings)) 'COFF_STRING_EXTENT'
    $Regions=[Collections.Generic.List[object]]::new(2*$Sections+1)
    Add-LimRegion $Regions $SymbolStart ($B.LongLength-$SymbolStart) $HeaderEnd $B.LongLength
    $Rows=[Collections.Generic.List[object]]::new($Sections)
    $Directive=$null;$DirectiveCount=0;$RelocTotal=0L
    for ($i=0;$i -lt $Sections;$i++) {
        $At=20L+40L*$i
        $Name=Read-LimCoffName $B $At $Strings $B.LongLength $true
        $Size=Read-LimLe $B ($At+16) 4 'COFF_SECTION';$Raw=Read-LimLe $B ($At+20) 4 'COFF_SECTION'
        $Rel=Read-LimLe $B ($At+24) 4 'COFF_SECTION';$Line=Read-LimLe $B ($At+28) 4 'COFF_SECTION'
        $Count=Read-LimLe $B ($At+32) 2 'COFF_SECTION';$LineCount=Read-LimLe $B ($At+34) 2 'COFF_SECTION'
        $Flags=Read-LimLe $B ($At+36) 4 'COFF_SECTION'
        if ($Name -ceq '.drectve') {
            $DirectiveCount++
            Assert-Lim ($DirectiveCount -eq 1 -and ($Flags -band 0x200L) -ne 0 -and $Count -eq 0 -and $Rel -eq 0 -and $Line -eq 0 -and $LineCount -eq 0 -and $Size -gt 0 -and $Size -le 65536) 'DIRECTIVE_SECTION'
        }
        Assert-Lim ((Read-LimLe $B ($At+8) 4 'COFF_SECTION') -eq 0 -and (Read-LimLe $B ($At+12) 4 'COFF_SECTION') -eq 0 -and $Line -eq 0 -and $LineCount -eq 0 -and ($Flags -band 0x01000000L) -eq 0) 'COFF_SECTION'
        if ($Raw -eq 0) {
            Assert-Lim ($Size -eq 0 -or (($Flags -band 0x80L) -ne 0 -and $Count -eq 0)) 'COFF_SECTION'
        } else { Add-LimRegion $Regions $Raw $Size $HeaderEnd $B.LongLength }
        if ($Count -eq 0) { Assert-Lim ($Rel -eq 0) 'COFF_SECTION' }
        else { Assert-Lim ($Raw -gt 0 -and $Size -gt 0) 'COFF_SECTION';Add-LimRegion $Regions $Rel (10L*$Count) $HeaderEnd $B.LongLength }
        $RelocTotal+=$Count
        Assert-Lim ($RelocTotal -le 262144) 'COFF_RELOCATION_CAP'
        $Rows.Add([pscustomobject]@{Name=$Name;Size=$Size;Raw=$Raw;Rel=$Rel;Count=$Count;Flags=$Flags})
        if ($Name -ceq '.drectve') {$Directive=$Rows[$Rows.Count-1]}
    }
    $Left=[long[]]@($Regions | ForEach-Object {$_.At})
    $Right=[long[]]@($Regions | ForEach-Object {$_.End})
    [Array]::Sort([Array]$Left,[Array]$Right)
    $Last=$HeaderEnd
    for ($i=0;$i -lt $Left.Length;$i++) {
        Assert-Lim ($Left[$i] -ge $Last -and $Right[$i] -gt $Left[$i]) 'COFF_REGION'
        $Last=$Right[$i]
    }
    if ($RequireDirectives) { Assert-Lim ($DirectiveCount -eq 1) 'DIRECTIVE_SECTION' }
    $Summary=$null
    if ($null -ne $Directive) {
        $Bytes=Copy-LimBytes $B $Directive.Raw $Directive.Size 'DIRECTIVE_SECTION'
        try {$Summary=Get-LimDirectiveSummary $Bytes $RequireDirectives}
        finally {[Array]::Clear($Bytes,0,$Bytes.Length)}
    }
    $Primary=[bool[]]::new($Slots)
    $NamesBySlot=[string[]]::new($Slots)
    $External=[bool[]]::new($Slots)
    $Definitions=[Collections.Generic.List[string]]::new()
    $References=[Collections.Generic.List[string]]::new()
    $Weak=[Collections.Generic.List[object]]::new()
    $ExternalNames=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $Slot=0;$PrimaryCount=0;$AuxCount=0;$NameBytes=0L
    while ($Slot -lt $Slots) {
        $At=$SymbolStart+18L*$Slot
        $Primary[$Slot]=$true;$PrimaryCount++
        $Name=Read-LimCoffName $B $At $Strings $B.LongLength $false
        $NameBytes+=$Name.Length
        Assert-Lim ($NameBytes -le 8388608L) 'COFF_NAME_BUDGET'
        $NamesBySlot[$Slot]=$Name
        $Value=Read-LimLe $B ($At+8) 4 'COFF_SYMBOL'
        $Section=Read-LimLe $B ($At+12) 2 'COFF_SYMBOL';if ($Section -ge 32768) {$Section-=65536}
        $Type=Read-LimLe $B ($At+14) 2 'COFF_SYMBOL';$Class=$B[$At+16];$Aux=$B[$At+17]
        Assert-Lim ($Section -ge -2 -and $Section -le $Sections -and $Aux -le ($Slots-$Slot-1)) 'COFF_SYMBOL'
        if ($Class -in @(2,105)) {
            $External[$Slot]=$true
            Assert-Lim ($ExternalNames.Add($Name)) 'COFF_EXTERNAL_DUPLICATE'
            if ($Class -eq 105 -or ($Class -eq 2 -and $Section -eq 0 -and $Aux -gt 0)) {
                if ($Class -eq 105) {Assert-Lim ($Aux -eq 1 -and $Section -eq 0 -and $Value -eq 0 -and $Type -in @(0,32)) 'WEAK_AUX'}
                else {Assert-Lim ($Aux -eq 1 -and $Value -eq 0 -and $Type -in @(0,32)) 'EXTERNAL_AUX'}
                $Extra=$At+18L
                $Reserved=$true
                for ($i=8;$i -lt 18;$i++) {if ($B[$Extra+$i] -ne 0) {$Reserved=$false}}
                if ($Class -eq 105) {Assert-Lim $Reserved 'WEAK_AUX'} else {Assert-Lim $Reserved 'EXTERNAL_AUX'}
                $Tag=Read-LimLe $B $Extra 4 'WEAK_TAG';$Mode=Read-LimLe $B ($Extra+4) 4 'WEAK_MODE'
                Assert-Lim ($Mode -eq 3) 'WEAK_MODE'
                $Weak.Add([pscustomobject]@{Name=$Name;Tag=$Tag;Mode=$Mode})
            } elseif ($Section -eq 0) {
                Assert-Lim ($Value -eq 0) 'COMMON_UNASSESSED'
                Assert-Lim ($Aux -eq 0 -and $Type -in @(0,32)) 'EXTERNAL_AUX'
                $References.Add($Name)
            } elseif ($Section -gt 0) {
                Assert-Lim ($Aux -eq 0 -and $Type -in @(0,32) -and $Value -le $Rows[$Section-1].Size) 'EXTERNAL_DEFINITION'
                $Definitions.Add($Name)
            } else {throw 'EXTERNAL_CLASS_UNASSESSED'}
        } else {
            Assert-Lim ($Class -in @(3,6,101,103,104)) 'COFF_STORAGE_UNASSESSED'
        }
        $AuxCount+=$Aux;$Slot+=1+$Aux
    }
    Assert-Lim ($Slot -eq $Slots -and $PrimaryCount+$AuxCount -eq $Slots) 'COFF_SYMBOL'
    $WeakResult=[Collections.Generic.List[object]]::new()
    foreach ($W in $Weak) {
        Assert-Lim ($W.Tag -lt $Slots -and $Primary[$W.Tag] -and $External[$W.Tag]) 'WEAK_TAG'
        $WeakResult.Add([pscustomobject]@{Name=$W.Name;Target=$NamesBySlot[$W.Tag];Mode=$W.Mode})
    }
    foreach ($Row in $Rows) {
        $L=[long[]]::new($Row.Count);$R=[long[]]::new($Row.Count)
        for ($i=0;$i -lt $Row.Count;$i++) {
            $At=$Row.Rel+10L*$i
            $Site=Read-LimLe $B $At 4 'RELOC_SITE';$Index=Read-LimLe $B ($At+4) 4 'RELOC_PRIMARY'
            $Type=Read-LimLe $B ($At+8) 2 'RELOC_TYPE'
            Assert-Lim ($Index -lt $Slots -and $Primary[$Index]) 'RELOC_PRIMARY'
            Assert-Lim ($Type -ge 1 -and $Type -le 12) 'RELOC_TYPE'
            $Width=4
            if ($Type -eq 1) {$Width=8} elseif ($Type -eq 10) {$Width=2} elseif ($Type -eq 12) {$Width=1}
            Assert-Lim ($Row.Size -ge $Width -and $Site -le ($Row.Size-$Width)) 'RELOC_SITE'
            $L[$i]=$Site;$R[$i]=$Site+$Width
        }
        [Array]::Sort([Array]$L,[Array]$R)
        for ($i=1;$i -lt $L.Length;$i++) {Assert-Lim ($L[$i] -ge $R[$i-1]) 'RELOC_OVERLAP'}
    }
    return [pscustomobject]@{Sections=$Sections;Slots=$Slots;Primary=$PrimaryCount;Aux=$AuxCount;Definitions=$Definitions.ToArray();References=$References.ToArray();Weak=$WeakResult.ToArray();Relocations=$RelocTotal;Directive=$Summary;Coverage='NEUTRAL_SHAPE_ONLY';TransitiveClosure='UNASSESSED';LinkAdmission=$false}
}
function Read-LimArchiveField([byte[]]$B,[long]$At,[int]$Count,[string]$Reason) {
    $Value=Get-LimAscii $B $At $Count $true $Reason
    return $Value.TrimEnd([char[]]@([char]32))
}
function Read-LimArchiveNumber([byte[]]$B,[long]$At,[int]$Count,[int]$Base,[bool]$Blank) {
    $Text=Read-LimArchiveField $B $At $Count 'ARCHIVE_NUMBER'
    if ($Text.Length -eq 0) {Assert-Lim $Blank 'ARCHIVE_NUMBER';return 0L}
    Assert-Lim ($Text -cmatch '\A[0-9]+\z') 'ARCHIVE_NUMBER'
    [long]$Value=0
    foreach ($Ch in $Text.ToCharArray()) {
        $Digit=[int]$Ch-48
        Assert-Lim ($Digit -ge 0 -and $Digit -lt $Base -and $Value -le ([long]::MaxValue-$Digit)/$Base) 'ARCHIVE_NUMBER'
        $Value=$Value*$Base+$Digit
    }
    return $Value
}
function Get-LimImportMetadata([byte[]]$B,[string]$Role) {
    Assert-Lim ($B.Length -ge 20 -and (Read-LimLe $B 0 2 'IMPORT_HEADER') -eq 0 -and (Read-LimLe $B 2 2 'IMPORT_HEADER') -eq 65535 -and (Read-LimLe $B 4 2 'IMPORT_HEADER') -eq 0 -and (Read-LimLe $B 6 2 'IMPORT_HEADER') -eq 0x8664) 'IMPORT_HEADER'
    $Size=Read-LimLe $B 12 4 'IMPORT_EXTENT'
    Assert-Lim ($Size -eq $B.Length-20 -and $Size -gt 0) 'IMPORT_EXTENT'
    $Info=Read-LimLe $B 18 2 'IMPORT_HEADER'
    Assert-Lim (($Info -band 3L) -eq 0 -and ($Info -band 0xffe0L) -eq 0) 'IMPORT_KIND'
    Assert-Lim ((($Info -shr 2) -band 7L) -eq 1) 'IMPORT_NAME_TYPE_UNASSESSED'
    $Name=Read-LimName $B 20 $B.Length 'IMPORT_NAME'
    $Dll=Read-LimName $B $Name.Next $B.Length 'IMPORT_DLL'
    Assert-Lim ($Dll.Next -eq $B.Length) 'IMPORT_EXTENT'
    $Expected=switch -CaseSensitive ($Role) {
        'CLDAPI_LIB' {'CldApi.dll';break}
        'KERNEL32_LIB' {'KERNEL32.dll';break}
        default {throw 'IMPORT_DLL'}
    }
    Assert-Lim ([string]::Equals($Dll.Name,$Expected,[StringComparison]::OrdinalIgnoreCase)) 'IMPORT_DLL'
    return [pscustomobject]@{Definitions=[string[]]@($Name.Name,('__imp_'+$Name.Name));References=[string[]]@();Weak=[object[]]@();Import=$true;LinkAdmission=$false;TransitiveImportClosure='UNASSESSED'}
}
function Read-LimDirectoryOne([byte[]]$B,$Meta,$Objects) {
    [long]$Pos=$Meta.Data;$End=$Meta.Data+$Meta.Extent
    $Count=Read-LimBe32 $B $Pos 'DIRECTORY_SHAPE';$Pos+=4
    Assert-Lim ($Count -gt 0 -and $Count -le 524288 -and $Pos -le ($End-4L*$Count)) 'DIRECTORY_SHAPE'
    $Offsets=[long[]]::new($Count);$Last=-1L
    for ($i=0;$i -lt $Count;$i++) {
        $At=Read-LimBe32 $B $Pos 'DIRECTORY_OFFSET';$Pos+=4
        Assert-Lim ($Objects.ContainsKey($At)) 'DIRECTORY_OFFSET'
        Assert-Lim ($At -ge $Last) 'DIRECTORY_ORDER'
        $Offsets[$i]=$At;$Last=$At
    }
    $Rows=[Collections.Generic.List[object]]::new($Count)
    for ($i=0;$i -lt $Count;$i++) {
        $Name=Read-LimName $B $Pos $End 'DIRECTORY_SHAPE';$Pos=$Name.Next
        $Rows.Add([pscustomobject]@{Name=$Name.Name;Offset=$Offsets[$i]})
    }
    Assert-Lim ($Pos -eq $End) 'DIRECTORY_SHAPE'
    return ,$Rows.ToArray()
}
function Read-LimDirectoryTwo([byte[]]$B,$Meta,$Objects,[long]$ExpectedCount,[long[]]$ExpectedOffsets) {
    [long]$Pos=$Meta.Data;$End=$Meta.Data+$Meta.Extent
    $Count=Read-LimLe $B $Pos 4 'DIRECTORY_SHAPE';$Pos+=4
    Assert-Lim ($Count -eq $ExpectedOffsets.Length -and $Count -gt 0 -and $Count -le 65536 -and $Pos -le ($End-4L*$Count-4)) 'DIRECTORY_SHAPE'
    $Offsets=[long[]]::new($Count)
    for ($i=0;$i -lt $Count;$i++) {
        $At=Read-LimLe $B $Pos 4 'DIRECTORY_OFFSET';$Pos+=4
        Assert-Lim ($Objects.ContainsKey($At)) 'DIRECTORY_OFFSET'
        Assert-Lim ($At -eq $ExpectedOffsets[$i]) 'DIRECTORY_ORDER'
        $Offsets[$i]=$At
    }
    $Names=Read-LimLe $B $Pos 4 'DIRECTORY_SHAPE';$Pos+=4
    Assert-Lim ($Names -eq $ExpectedCount -and $Names -gt 0 -and $Names -le 524288 -and $Pos -le ($End-2L*$Names)) 'DIRECTORY_SHAPE'
    $Indices=[int[]]::new($Names)
    for ($i=0;$i -lt $Names;$i++) {
        $Index=Read-LimLe $B $Pos 2 'DIRECTORY_INDEX';$Pos+=2
        Assert-Lim ($Index -ge 1 -and $Index -le $Count) 'DIRECTORY_INDEX'
        $Indices[$i]=[int]($Index-1)
    }
    $Rows=[Collections.Generic.List[object]]::new($Names);$Last=''
    for ($i=0;$i -lt $Names;$i++) {
        $Name=Read-LimName $B $Pos $End 'DIRECTORY_SHAPE';$Pos=$Name.Next
        if ($i -gt 0) {Assert-Lim ([StringComparer]::Ordinal.Compare($Name.Name,$Last) -ge 0) 'DIRECTORY_ORDER'}
        $Rows.Add([pscustomobject]@{Name=$Name.Name;Offset=$Offsets[$Indices[$i]]})
        $Last=$Name.Name
    }
    Assert-Lim ($Pos -eq $End) 'DIRECTORY_SHAPE'
    return ,$Rows.ToArray()
}
function Get-LimArchiveMetadata([byte[]]$B,[string]$Role) {
    Assert-Lim ($B.Length -ge 8 -and $B.Length -le 16777216) 'ARCHIVE_EXTENT'
    Assert-Lim ([Text.Encoding]::ASCII.GetString($B,0,8) -ceq ("!<arch>"+[char]10)) 'ARCHIVE_SIGNATURE'
    [long]$Pos=8;$Pads=0;$LongIndex=$null
    $Rows=[Collections.Generic.List[object]]::new()
    $Objects=[Collections.Generic.Dictionary[long,object]]::new()
    $Offsets=[Collections.Generic.List[long]]::new()
    while ($Pos -lt $B.Length) {
        Assert-Lim ($Rows.Count -lt 65536 -and ($Pos%2) -eq 0 -and $Pos -le ($B.LongLength-60)) 'ARCHIVE_EXTENT'
        Assert-Lim ($B[$Pos+58] -eq 96 -and $B[$Pos+59] -eq 10) 'ARCHIVE_HEADER'
        $Name=Read-LimArchiveField $B $Pos 16 'ARCHIVE_NAME'
        $null=Read-LimArchiveNumber $B ($Pos+16) 12 10 $true
        $null=Read-LimArchiveNumber $B ($Pos+28) 6 10 $true
        $null=Read-LimArchiveNumber $B ($Pos+34) 6 10 $true
        $null=Read-LimArchiveNumber $B ($Pos+40) 8 8 $true
        $Count=Read-LimArchiveNumber $B ($Pos+48) 10 10 $false
        $Data=$Pos+60
        Assert-Lim ($Count -ge 0 -and $Count -le ($B.LongLength-$Data)) 'ARCHIVE_EXTENT'
        $Row=[pscustomobject]@{At=$Pos;Data=$Data;Extent=$Count;Name=$Name;Info=$null}
        if ($Rows.Count -lt 2) {
            Assert-Lim ($Name -ceq '/' -and $Count -ge 4) 'DIRECTORY_SHAPE'
        } elseif ($Name -ceq '//') {
            Assert-Lim ($Rows.Count -eq 2 -and $null -eq $LongIndex) 'ARCHIVE_NAME'
            $LongIndex=[Collections.Generic.HashSet[long]]::new()
            $P=$Data;$End=$Data+$Count
            while ($P -lt $End) {
                $Start=$P
                while ($P -lt $End -and $B[$P] -ne 0) {
                    Assert-Lim ($B[$P] -ge 32 -and $B[$P] -le 126 -and ($P-$Start) -lt 1024) 'LONGNAME_TEXT'
                    $P++
                }
                Assert-Lim ($P -lt $End -and $P -gt $Start) 'LONGNAME_TERMINAL'
                Assert-Lim ($LongIndex.Add($Start-$Data)) 'LONGNAME_BOUNDARY'
                $P++
            }
        } else {
            Assert-Lim ($Count -ge 20) 'ARCHIVE_EXTENT'
            if ($Name.StartsWith('/',[StringComparison]::Ordinal)) {
                Assert-Lim ($Name -cmatch '\A/[0-9]{1,15}\z') 'ARCHIVE_NAME'
                Assert-Lim ($null -ne $LongIndex -and $LongIndex.Contains([long]($Name.Substring(1)))) 'LONGNAME_BOUNDARY'
            } else {
                Assert-Lim ($Name.Length -ge 2 -and $Name.EndsWith('/',[StringComparison]::Ordinal) -and $Name.IndexOf('/') -eq $Name.Length-1) 'ARCHIVE_NAME'
            }
            $Objects.Add($Pos,$Row);$Offsets.Add($Pos)
        }
        $Rows.Add($Row);$Pos=$Data+$Count
        if (($Pos%2) -ne 0) {
            Assert-Lim ($Pos -lt $B.Length -and $B[$Pos] -eq 10) 'ARCHIVE_PAD'
            $Pos++;$Pads++
        }
    }
    Assert-Lim ($Pos -eq $B.Length -and $Rows.Count -ge 3 -and $Objects.Count -gt 0 -and $Rows.Count -eq (2+$Objects.Count+[int]($null -ne $LongIndex))) 'ARCHIVE_EXTENT'
    $One=Read-LimDirectoryOne $B $Rows[0] $Objects
    $Two=Read-LimDirectoryTwo $B $Rows[1] $Objects $One.Length ($Offsets.ToArray())
    $OneKey=[string[]]@($One | ForEach-Object {$_.Name+[char]0+$_.Offset.ToString([Globalization.CultureInfo]::InvariantCulture)})
    $TwoKey=[string[]]@($Two | ForEach-Object {$_.Name+[char]0+$_.Offset.ToString([Globalization.CultureInfo]::InvariantCulture)})
    [Array]::Sort([Array]$OneKey,[Collections.IComparer][StringComparer]::Ordinal);[Array]::Sort([Array]$TwoKey,[Collections.IComparer][StringComparer]::Ordinal)
    for ($i=0;$i -lt $OneKey.Length;$i++) {Assert-Lim ($OneKey[$i] -ceq $TwoKey[$i]) 'DIRECTORY_RELATION'}
    foreach ($At in $Offsets) {
        $Member=$Objects[$At]
        $Bytes=Copy-LimBytes $B $Member.Data $Member.Extent 'ARCHIVE_EXTENT'
        try {
            if ((Read-LimLe $Bytes 0 2 'IMPORT_HEADER') -eq 0 -and (Read-LimLe $Bytes 2 2 'IMPORT_HEADER') -eq 65535) {
                $Member.Info=Get-LimImportMetadata $Bytes $Role
            } else {
                $Member.Info=Get-LimCoffMetadata $Bytes $false
            }
        } finally {[Array]::Clear($Bytes,0,$Bytes.Length)}
    }
    foreach ($Entry in $Two) {
        $Info=$Objects[$Entry.Offset].Info
        Assert-Lim ($Entry.Name -cin $Info.Definitions) 'MEMBER_DEFINITION'
    }
    return [pscustomobject]@{Members=$Rows.Count;Objects=$Objects.Count;Pads=$Pads;DirectoryRows=$Two.Length;Offsets=$Offsets.ToArray();Rows=$Two;LinkAdmission=$false;TransitiveClosure='UNASSESSED'}
}
function Get-LimGraphResult([string]$Reason) {
    return [pscustomobject]@{reason=$Reason;linkAdmission=$false}
}
function Test-LimGraphName([string]$Name) {
    return ($null -ne $Name -and $Name -cmatch '\A[!-~]{1,1024}\z')
}
function Assert-LimGraphNameList($Values,[int]$Cap,[string]$Reason) {
    Assert-Lim ($null -ne $Values -and $Values.Count -le $Cap) $Reason
    foreach ($Name in $Values) {Assert-Lim ($Name -is [string] -and (Test-LimGraphName $Name)) $Reason}
}
function Get-LimGraphRoles {
    return ,([string[]]@('CLDAPI_LIB','KERNEL32_LIB','ADVAPI32_LIB','OLDNAMES','MSVCRT','MSVCPRT','VCRUNTIME','UCRT'))
}
function Get-LimGraphMetadata($InputRecord) {
    try {
        $Roles=Get-LimGraphRoles
        $Root=$InputRecord.root;$Members=$InputRecord.members
        Assert-Lim ($null -ne $Root -and $null -ne $Members -and $Members.Count -le 6933) 'GRAPH_SHAPE'
        Assert-Lim ($Root.ownerKnown -is [bool] -and $Root.sameEpoch -is [bool] -and $Root.closeKnown -is [bool] -and $Root.ownerKnown -and $Root.sameEpoch) 'OWNER_STATE'
        Assert-Lim ($Root.memberCap -is [long] -or $Root.memberCap -is [int]) 'MEMBER_CAP'
        Assert-Lim ($Root.memberCap -ge 0 -and $Root.memberCap -le 256) 'MEMBER_CAP'
        Assert-Lim ($Root.common.Count -eq 0) 'COMMON_UNASSESSED'
        Assert-Lim ($Root.startup -is [string] -and $Root.startup -ceq 'wmainCRTStartup') 'STARTUP_UNRESOLVED'
        Assert-LimGraphNameList $Root.defs 32768 'GRAPH_SHAPE'
        Assert-LimGraphNameList $Root.refs 32768 'GRAPH_SHAPE'
        Assert-LimGraphNameList $Root.directives 256 'DIRECTIVE_ROLE'
        $Defined=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        $Needed=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        $Seeds=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        foreach ($Name in $Root.defs) {Assert-Lim ($Defined.Add($Name)) 'DIRECT_DUPLICATE'}
        foreach ($Name in $Root.refs) {$null=$Needed.Add($Name);$null=$Seeds.Add($Name)}
        $null=$Needed.Add($Root.startup);$null=$Seeds.Add($Root.startup)
        foreach ($Directive in $Root.directives) {Assert-Lim ($Directive -cin $Roles) 'DIRECTIVE_ROLE'}
        Assert-Lim ($Root.weak.Count -le 32768) 'GRAPH_SHAPE'
        $Weak=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
        foreach ($W in $Root.weak) {
            Assert-Lim ($W.name -is [string] -and $W.target -is [string] -and (Test-LimGraphName $W.name) -and (Test-LimGraphName $W.target)) 'WEAK_TAG'
            Assert-Lim ($W.mode -eq 3) 'WEAK_MODE'
            Assert-Lim (-not $Weak.ContainsKey($W.name)) 'WEAK_DUPLICATE'
            $Weak.Add($W.name,$W.target)
            $null=$Seeds.Add($W.target)
        }
        foreach ($W in $Root.weak) {
            $Seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
            $null=$Seen.Add($W.name);$Name=$W.target
            while ($Weak.ContainsKey($Name)) {
                Assert-Lim ($Seen.Add($Name) -and $Seen.Count -le 32768) 'WEAK_CYCLE'
                $Name=$Weak[$Name]
            }
            Assert-Lim ($Defined.Contains($Name) -or $Name -cin $Root.refs) 'WEAK_TAG'
            $null=$Needed.Add($Name)
        }
        $MemberKeys=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        $Providers=[Collections.Generic.Dictionary[string,Collections.Generic.List[object]]]::new([StringComparer]::Ordinal)
        $IndexCount=0L;$NameBytes=0L
        foreach ($Member in $Members) {
            Assert-Lim ($Member.role -is [string] -and $Member.role -cin $Roles) 'ARCHIVE_ROLE'
            Assert-Lim (($Member.id -is [int] -or $Member.id -is [long]) -and $Member.id -ge 0 -and $Member.id -lt 65536) 'GRAPH_SHAPE'
            $Key=$Member.role+':'+$Member.id.ToString([Globalization.CultureInfo]::InvariantCulture)
            Assert-Lim ($MemberKeys.Add($Key)) 'ARCHIVE_MEMBER_DUPLICATE'
            Assert-LimGraphNameList $Member.indexed 32768 'GRAPH_SHAPE'
            $Once=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
            foreach ($Name in $Member.indexed) {
                Assert-Lim ($Once.Add($Name)) 'DIRECTORY_DUPLICATE'
                $IndexCount++;$NameBytes+=$Name.Length
                Assert-Lim ($IndexCount -le 524288 -and $NameBytes -le 33554432L) 'GRAPH_CAP'
                if (-not $Providers.ContainsKey($Name)) {$Providers.Add($Name,[Collections.Generic.List[object]]::new())}
                $Providers[$Name].Add($Member)
            }
        }
        $Selected=[Collections.Generic.List[string]]::new()
        $SelectedSet=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        $Edges=[Collections.Generic.List[object]]::new()
        [long]$EdgeBudget=0
        while ($true) {
            $Pending=[Collections.Generic.List[string]]::new()
            foreach ($Name in $Needed) {if (-not $Defined.Contains($Name)) {$Pending.Add($Name)}}
            Assert-Lim ($Needed.Count -le 32768 -and $Defined.Count -le 32768 -and $Pending.Count -le 32768) 'GRAPH_CAP'
            if ($Pending.Count -eq 0) {break}
            $PendingRows=Get-LimSorted ($Pending.ToArray())
            $Name=$PendingRows[0]
            if (-not $Providers.ContainsKey($Name)) {
                if ($Name -ceq $Root.startup) {throw 'STARTUP_UNRESOLVED'}
                throw 'UNRESOLVED'
            }
            $Candidates=$Providers[$Name]
            Assert-Lim ($Candidates.Count -eq 1) 'AMBIGUOUS'
            $Member=$Candidates[0]
            $Key=$Member.role+':'+$Member.id.ToString([Globalization.CultureInfo]::InvariantCulture)
            Assert-Lim (-not $SelectedSet.Contains($Key) -and $Name -cin $Member.defs) 'MEMBER_DEFINITION'
            Assert-Lim ($Selected.Count -lt $Root.memberCap -and $Selected.Count -lt 256) 'MEMBER_CAP'
            Assert-Lim ($Member.ownerKnown -is [bool] -and $Member.ownerKnown) 'OWNER_STATE'
            Assert-Lim ($Member.common.Count -eq 0) 'COMMON_UNASSESSED'
            Assert-Lim ($Member.weak.Count -eq 0) 'MEMBER_WEAK_UNASSESSED'
            Assert-LimGraphNameList $Member.defs 32768 'GRAPH_SHAPE'
            Assert-LimGraphNameList $Member.refs 32768 'GRAPH_SHAPE'
            Assert-LimGraphNameList $Member.imports 32768 'GRAPH_SHAPE'
            Assert-LimGraphNameList $Member.directives 256 'DIRECTIVE_ROLE'
            foreach ($Directive in $Member.directives) {Assert-Lim ($Directive -cin $Roles) 'DIRECTIVE_ROLE'}
            $New=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
            foreach ($Def in $Member.defs) {
                Assert-Lim ($New.Add($Def) -and -not $Defined.Contains($Def)) 'DUPLICATE_DEFINITION'
            }
            $EdgeBudget+=$Member.refs.Count+$Member.imports.Count
            Assert-Lim ($EdgeBudget -le 32768) 'GRAPH_CAP'
            Assert-Lim ($SelectedSet.Add($Key)) 'MEMBER_DEFINITION'
            $Selected.Add($Key)
            $Edges.Add([ordered]@{request=$Name;role=$Member.role;member=$Member.id})
            foreach ($Def in $New) {$null=$Defined.Add($Def)}
            foreach ($Request in (@($Member.refs)+@($Member.imports))) {$null=$Needed.Add($Request)}
        }
        Assert-Lim $Root.closeKnown 'RETIRE_UNKNOWN'
        $SeedRows=Get-LimSorted ([string[]]@($Seeds))
        $DefRows=Get-LimSorted ([string[]]@($Defined))
        $NeedRows=Get-LimSorted ([string[]]@($Needed))
        $Canonical=[ordered]@{seed=$SeedRows;selected=$Selected.ToArray();edges=$Edges.ToArray();defined=$DefRows;requested=$NeedRows}
        $Text=ConvertTo-Json -InputObject $Canonical -Depth 10 -Compress
        $Bytes=[Text.UTF8Encoding]::new($false,$true).GetBytes($Text)
        try {
            return [pscustomobject]@{reason='METADATA_COVERED';linkAdmission=$false;selected=$Selected.ToArray();edges=$Edges.ToArray();defined=$Defined.Count;requested=$Needed.Count;canonical=@($Bytes.Length,(Get-LimSha $Bytes))}
        } finally {[Array]::Clear($Bytes,0,$Bytes.Length)}
    } catch {
        $Reason=$_.Exception.Message
        if ($Reason -cnotin @('GRAPH_SHAPE','OWNER_STATE','MEMBER_CAP','COMMON_UNASSESSED','STARTUP_UNRESOLVED','DIRECT_DUPLICATE','DIRECTIVE_ROLE','WEAK_TAG','WEAK_MODE','WEAK_DUPLICATE','WEAK_CYCLE','ARCHIVE_ROLE','ARCHIVE_MEMBER_DUPLICATE','DIRECTORY_DUPLICATE','GRAPH_CAP','UNRESOLVED','AMBIGUOUS','MEMBER_DEFINITION','MEMBER_WEAK_UNASSESSED','DUPLICATE_DEFINITION','RETIRE_UNKNOWN')) {$Reason='MANAGED_UNKNOWN'}
        return (Get-LimGraphResult $Reason)
    }
}
