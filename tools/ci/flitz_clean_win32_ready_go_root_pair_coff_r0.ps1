# Original neutral two-root ordinary COFF observation only. No linker or native authority.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
function Need-RootPair([bool]$ok,[string]$reason){if(-not $ok){throw $reason}}
function Match-RootPairBytes([byte[]]$wire,[long]$at,[byte[]]$wanted){
    if($at-lt0 -or $at-gt$wire.LongLength -or $wanted.LongLength-gt($wire.LongLength-$at)){return $false}
    for($i=0;$i-lt$wanted.Length;$i++){if($wire[$at+$i]-ne$wanted[$i]){return $false}}
    return $true
}
function Read-RootPairName([byte[]]$wire,[long]$at,[long]$strAt,[long]$strBytes){
    $longName=([BitConverter]::ToUInt32($wire,[int]$at)-eq0)
    if($longName){
        [long]$offset=[BitConverter]::ToUInt32($wire,[int]($at+4))
        Need-RootPair ($offset-ge4 -and $offset-lt$strBytes) 'SYMBOL_LONG'
        $start=$strAt+$offset;$bound=[Math]::Min(1025L,$strBytes-$offset)
    }else{$start=$at;$bound=8L}
    [long]$count=0
    while($count-lt$bound -and $wire[$start+$count]-ne0){
        Need-RootPair ($wire[$start+$count]-ge32 -and $wire[$start+$count]-le126) 'SYMBOL_LONG'
        $count++
    }
    Need-RootPair ($count-ge1 -and $count-le1024 -and (-not$longName -or $count-lt$bound)) 'SYMBOL_LONG'
    if(-not$longName){for($i=$count;$i-lt8;$i++){Need-RootPair ($wire[$start+$i]-eq0) 'SYMBOL_LONG'}}
    [pscustomobject]@{offset=$start;length=$count}
}
function Read-RootPairDirective([byte[]]$wire,[long]$at,[long]$extent){
    Need-RootPair ($extent-ge1 -and $extent-le65536 -and $at-ge0 -and $extent-le($wire.LongLength-$at)) 'DIRECTIVE_SHAPE'
    for($i=0L;$i-lt$extent;$i++){
        $b=$wire[$at+$i]
        Need-RootPair (($b-ge32 -and $b-le126)-or$b-eq9) 'DIRECTIVE_TEXT'
    }
    $text=[Text.Encoding]::ASCII.GetString($wire,[int]$at,[int]$extent)
    $words=[regex]::Split($text.Trim([char[]]@(32,9)),'[ \t]+')
    Need-RootPair ($words.Count-ge1 -and $words.Count-le256) 'DIRECTIVE_TOKEN_COUNT'
    $libraries=0;$mismatches=0
    foreach($word in $words){
        Need-RootPair ($word.Length-ge1 -and $word.Length-le256) 'DIRECTIVE_TOKEN_COUNT'
        if($word.StartsWith('/DEFAULTLIB:',[StringComparison]::Ordinal)){
            Need-RootPair ($word-ceq'/DEFAULTLIB:msvcrt') 'DIRECTIVE_LIBRARY';$libraries++
        }elseif($word.StartsWith('/FAILIFMISMATCH:',[StringComparison]::Ordinal)){
            Need-RootPair ($word-ceq'/FAILIFMISMATCH:"_MSC_VER=1900"') 'DIRECTIVE_MISMATCH';$mismatches++
        }else{throw 'DIRECTIVE_OPTION'}
    }
    Need-RootPair ($libraries-eq1 -and $mismatches-eq1 -and $words.Count-eq2) 'DIRECTIVE_CONSERVATION'
    [pscustomobject]@{tokens=$words.Count;libraries=$libraries;mismatches=$mismatches;bytes=$extent}
}
function Read-RootPairCoff([byte[]]$wire,[int]$rootRole,[int]$boundRole){
    Need-RootPair ($rootRole-in@(0,1) -and $rootRole-eq$boundRole) 'ROOT_ROLE'
    Need-RootPair ($null-ne$wire -and $wire.LongLength-ge60 -and $wire.LongLength-le16777216 -and [BitConverter]::IsLittleEndian) 'HEADER'
    Need-RootPair ([BitConverter]::ToUInt16($wire,0)-eq0x8664 -and [BitConverter]::ToUInt16($wire,16)-eq0 -and [BitConverter]::ToUInt16($wire,18)-eq0) 'HEADER'
    [int]$sectionCount=[BitConverter]::ToUInt16($wire,2);[long]$tableEnd=20L+40L*$sectionCount
    Need-RootPair ($sectionCount-ge1 -and $sectionCount-le4096 -and $tableEnd-le$wire.LongLength) 'SECTION_TABLE'
    [long]$symAt=[BitConverter]::ToUInt32($wire,8);[int]$symbolSlots=0
    [long]$symWide=[BitConverter]::ToUInt32($wire,12)
    Need-RootPair ($symWide-ge1 -and $symWide-le32768 -and $symAt-ge$tableEnd -and $symAt-le($wire.LongLength-4L) -and 18L*$symWide-le($wire.LongLength-$symAt-4L)) 'SYMBOL_EXTENT'
    $symbolSlots=[int]$symWide;[long]$strAt=$symAt+18L*$symbolSlots
    [long]$strBytes=[BitConverter]::ToUInt32($wire,[int]$strAt)
    Need-RootPair ($strBytes-ge4 -and $strBytes-eq($wire.LongLength-$strAt)) 'STRING_TERMINAL'
    $sections=[Collections.Generic.List[object]]::new($sectionCount)
    $ranges=[Collections.Generic.List[object]]::new(2*$sectionCount)
    $directiveName=[Text.Encoding]::ASCII.GetBytes('.drectve');$textName=[Text.Encoding]::ASCII.GetBytes(('.text'+[char]0+[char]0+[char]0));$directiveCount=0;$chosen=$null
    for($si=0;$si-lt$sectionCount;$si++){
        $h=20+40*$si;$isDirective=Match-RootPairBytes $wire $h $directiveName
        $row=[pscustomobject]@{ordinal=$si;rawSize=[long][BitConverter]::ToUInt32($wire,$h+16);rawAt=[long][BitConverter]::ToUInt32($wire,$h+20);relAt=[long][BitConverter]::ToUInt32($wire,$h+24);lineAt=[long][BitConverter]::ToUInt32($wire,$h+28);relCount=[int][BitConverter]::ToUInt16($wire,$h+32);lineCount=[int][BitConverter]::ToUInt16($wire,$h+34);flags=[long][BitConverter]::ToUInt32($wire,$h+36);directive=$isDirective;text=(Match-RootPairBytes $wire $h $textName)}
        $sections.Add($row)
        if($isDirective){$directiveCount++;$chosen=$row}
    }
    Need-RootPair ($directiveCount-eq1) 'DIRECTIVE_CARDINALITY'
    Need-RootPair (($chosen.flags-band512L)-ne0 -and $chosen.rawAt-ne0 -and $chosen.rawSize-ge1 -and $chosen.rawSize-le65536) 'DIRECTIVE_SHAPE'
    Need-RootPair ($chosen.relAt-eq0 -and $chosen.relCount-eq0 -and $chosen.lineAt-eq0 -and $chosen.lineCount-eq0) 'DIRECTIVE_RELOC'
    [long]$totalRelocations=0
    foreach($section in $sections){
        if($section.rawAt-eq0){
            Need-RootPair ($section.rawSize-eq0 -or ($section.flags-band128L)-ne0) 'RAW_EXTENT'
        }else{
            Need-RootPair ($section.rawAt-ge$tableEnd -and $section.rawAt-le$symAt -and $section.rawSize-le($symAt-$section.rawAt)) 'RAW_EXTENT'
            if($section.rawSize-ne0){$ranges.Add([pscustomobject]@{lo=$section.rawAt;hi=$section.rawAt+$section.rawSize})}
        }
        Need-RootPair ($section.lineAt-eq0 -and $section.lineCount-eq0) 'LINE_UNSUPPORTED'
        Need-RootPair (($section.flags-band16777216L)-eq0) 'RELOC_SPECIAL'
        if($section.relCount-eq0){Need-RootPair ($section.relAt-eq0) 'RELOC_EXTENT'}
        else{
            Need-RootPair ($section.relAt-ge$tableEnd -and $section.relAt-le$symAt -and 10L*$section.relCount-le($symAt-$section.relAt)) 'RELOC_EXTENT'
            Need-RootPair ($totalRelocations-le(131072L-$section.relCount)) 'RELOC_EXTENT'
            $totalRelocations+=$section.relCount;$ranges.Add([pscustomobject]@{lo=$section.relAt;hi=$section.relAt+10L*$section.relCount})
        }
    }
    [long]$previous=$tableEnd
    foreach($range in @($ranges | Sort-Object -Property lo,hi)){
        Need-RootPair ($range.lo-ge$previous -and $range.hi-gt$range.lo) 'RAW_OVERLAP';$previous=$range.hi
    }
    $primary=[bool[]]::new($symbolSlots)
    $shapePrefix=[Text.Encoding]::ASCII.GetBytes('?flitzfs_borrow_gateway_r0_compile_shape@@')
    $mainName=[Text.Encoding]::ASCII.GetBytes('main')
    $shapeRows=[Collections.Generic.List[object]]::new(2);$mainRows=[Collections.Generic.List[object]]::new(2)
    $primaryCount=0;$auxCount=0;$slot=0
    while($slot-lt$symbolSlots){
        [long]$at=$symAt+18L*$slot
        [int]$aux=$wire[$at+17]
        Need-RootPair ($aux-le($symbolSlots-$slot-1)) 'SYMBOL_AUX'
        [int]$sectionNumber=[BitConverter]::ToInt16($wire,[int]($at+12))
        Need-RootPair ($sectionNumber-ge-2 -and $sectionNumber-le$sectionCount) 'SYMBOL_SECTION'
        $span=Read-RootPairName $wire $at $strAt $strBytes
        $primary[$slot]=$true;$primaryCount++;$auxCount+=$aux
        $isShape=($span.length-ge$shapePrefix.Length -and (Match-RootPairBytes $wire $span.offset $shapePrefix))
        $isMain=($span.length-eq4 -and (Match-RootPairBytes $wire $span.offset $mainName))
        if($isShape -or $isMain){
            $symbol=[pscustomobject]@{index=$slot;offset=$span.offset;length=$span.length;section=$sectionNumber;value=[long][BitConverter]::ToUInt32($wire,[int]($at+8));kind=[int][BitConverter]::ToUInt16($wire,[int]($at+14));storage=[int]$wire[$at+16];aux=$aux}
            if($isShape){Need-RootPair ($shapeRows.Count-lt2) 'SHAPE_CARDINALITY';$shapeRows.Add($symbol)}
            if($isMain){Need-RootPair ($mainRows.Count-lt2) 'ENTRY_CARDINALITY';$mainRows.Add($symbol)}
        }
        $slot+=1+$aux
    }
    Need-RootPair ($slot-eq$symbolSlots -and $primaryCount+$auxCount-eq$symbolSlots) 'SYMBOL_AUX'
    $ordinary=0;$absolute=0;$shapeRelocations=0
    foreach($section in $sections){
        for($ir=0;$ir-lt$section.relCount;$ir++){
            [long]$rr=$section.relAt+10L*$ir
            [int]$rtype=[BitConverter]::ToUInt16($wire,[int]($rr+8))
            if($rtype-eq0){$absolute++;continue}
            if($rtype-in@(14,15,16)){throw 'RELOC_SPECIAL'}
            Need-RootPair ($rtype-eq4) 'RELOC_TYPE'
            [long]$target=[BitConverter]::ToUInt32($wire,[int]($rr+4))
            Need-RootPair ($target-lt$symbolSlots) 'RELOC_INDEX'
            Need-RootPair ($primary[$target]) 'RELOC_AUX'
            [long]$address=[BitConverter]::ToUInt32($wire,[int]$rr)
            Need-RootPair ($section.rawAt-ne0 -and $section.rawSize-ge4 -and $address-le($section.rawSize-4L)) 'RELOC_SPAN'
            $ordinary++
            if($shapeRows.Count-eq1 -and $target-eq$shapeRows[0].index){
                if($rootRole-eq1){Need-RootPair ($section.text -and ($section.flags-band32L)-ne0 -and ($section.flags-band536870912L)-ne0) 'SHAPE_RELOC_CLASS'}
                $shapeRelocations++
            }
        }
    }
    Need-RootPair ($ordinary+$absolute-eq$totalRelocations) 'RELOC_CONSERVATION'
    $directive=Read-RootPairDirective $wire $chosen.rawAt $chosen.rawSize
    Need-RootPair ($mainRows.Count-eq$rootRole) 'ENTRY_CARDINALITY'
    Need-RootPair ($shapeRows.Count-eq1) 'SHAPE_CARDINALITY'
    $shapeRow=$shapeRows[0]
    if($rootRole-eq0){
        Need-RootPair ($shapeRow.storage-eq2 -and $shapeRow.kind-eq32 -and $shapeRow.section-gt0) 'SHAPE_DEFINITION'
        Need-RootPair ($shapeRow.value-lt$sections[$shapeRow.section-1].rawSize) 'SHAPE_DEFINITION'
    }else{
        $entry=$mainRows[0]
        Need-RootPair ($entry.storage-eq2 -and $entry.kind-eq32 -and $entry.section-gt0) 'ENTRY_DEFINITION'
        Need-RootPair ($entry.value-lt$sections[$entry.section-1].rawSize) 'ENTRY_DEFINITION'
        Need-RootPair ($shapeRow.storage-eq2 -and $shapeRow.kind-eq32 -and $shapeRow.section-eq0 -and $shapeRow.value-eq0 -and $shapeRow.aux-eq0) 'SHAPE_REFERENCE'
        Need-RootPair ($shapeRelocations-gt0) 'SHAPE_RELOC_ABSENT'
        Need-RootPair ($shapeRelocations-eq1) 'SHAPE_RELOC_COUNT'
    }
    # Name offset is a borrow into the caller's still-owned raw object, not a retained identity.
    [pscustomobject]@{role=$rootRole;extent=$wire.LongLength;sections=$sectionCount;slots=$symbolSlots;primary=$primaryCount;aux=$auxCount;ordinary=$ordinary;absolute=$absolute;shapeOccurrences=$shapeRows.Count;shapeRelocations=$shapeRelocations;nameOffset=$shapeRow.offset;nameLength=$shapeRow.length;directive=$directive;prelinkAdmission=$false;raw=$false}
}
function New-RootPairNameOwner{
    [pscustomobject]@{state='IDLE';bytes=$null;extent=0;root0Cleared=$false;compared=$false;clearAttempted=$false}
}
function Reserve-RootPairName($owner,[byte[]]$wire,$obs){
    if($owner.state-cne'IDLE'){$owner.state='UNKNOWN';throw 'OWNER_UNKNOWN'}
    Need-RootPair ($obs.nameLength-ge1 -and $obs.nameLength-le1024) 'CAP_REFUSED'
    Need-RootPair ($obs.role-eq0 -and $obs.extent-eq$wire.LongLength -and $obs.nameOffset-ge0 -and $obs.nameLength-le($wire.LongLength-$obs.nameOffset)) 'OWNER_UNQUALIFIED'
    $owner.state='COPY_PENDING';$owner.extent=[int]$obs.nameLength
    try{
        $owner.bytes=[byte[]]::new($owner.extent)
        [Array]::Copy($wire,[long]$obs.nameOffset,$owner.bytes,0L,[long]$owner.extent)
        $owner.state='OWNED'
    }catch{$owner.state='UNKNOWN';throw 'OWNER_UNKNOWN'}
}
function Mark-RootPairFirstRawKnown($owner,[bool]$known){
    if($owner.state-cne'OWNED' -or $owner.root0Cleared -or -not$known){$owner.state='UNKNOWN';throw 'OWNER_UNKNOWN'}
    $owner.root0Cleared=$true
}
function Compare-RootPairName($owner,[byte[]]$wire,$obs){
    if($owner.state-cne'OWNED' -or -not$owner.root0Cleared -or $owner.compared){$owner.state='UNKNOWN';throw 'OWNER_UNKNOWN'}
    Need-RootPair ($null-ne$owner.bytes -and $owner.bytes.Length-eq$owner.extent -and $obs.role-eq1 -and $obs.extent-eq$wire.LongLength -and $obs.nameLength-ge1 -and $obs.nameLength-le1024 -and $obs.nameOffset-ge0 -and $obs.nameLength-le($wire.LongLength-$obs.nameOffset)) 'OWNER_UNQUALIFIED'
    $owner.compared=$true
    Need-RootPair ($obs.nameLength-eq$owner.extent -and (Match-RootPairBytes $wire $obs.nameOffset $owner.bytes)) 'SHAPE_NAME_EQUALITY'
}
function Retire-RootPairName($owner,[bool]$secondRawKnown){
    if($owner.state-cne'OWNED' -or -not$owner.root0Cleared -or -not$secondRawKnown -or $owner.clearAttempted){$owner.state='UNKNOWN';throw 'OWNER_UNKNOWN'}
    $owner.clearAttempted=$true
    try{
        Need-RootPair ($null-ne$owner.bytes -and $owner.bytes.Length-eq$owner.extent) 'OWNER_UNQUALIFIED'
        [Array]::Clear($owner.bytes,0,$owner.bytes.Length)
        $owner.bytes=$null;$owner.extent=0;$owner.state='RETIRED'
    }catch{$owner.state='UNKNOWN';throw 'OWNER_UNKNOWN'}
}
