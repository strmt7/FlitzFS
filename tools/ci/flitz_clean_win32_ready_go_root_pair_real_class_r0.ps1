# Original same-held two-root AMD64 COFF metadata observation; no linker admission.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
function Need-RC([bool]$ok,[string]$reason){if(-not $ok){throw $reason}}
function Test-RCKnownReason([string]$reason){
    return $reason-cin@('ROOT_ROLE','HEADER','SECTION_TABLE','SYMBOL_EXTENT','STRING_TERMINAL','SECTION_NAME','DIRECTIVE_CARDINALITY','DIRECTIVE_SHAPE','DIRECTIVE_RELOC','RAW_EXTENT','LINE_UNSUPPORTED','RELOC_SPECIAL','RELOC_EXTENT','RAW_OVERLAP','SYMBOL_AUX','SYMBOL_SECTION','SYMBOL_NAME','SHAPE_NAME_SUFFIX','NAME_WORK_CAP','RELOC_UNSUPPORTED','RELOC_INDEX','RELOC_AUX','RELOC_SPAN','SHAPE_RELOC_CLASS','DIRECTIVE_EXTENT','DIRECTIVE_TEXT','DIRECTIVE_TOKEN_COUNT','DIRECTIVE_TOKEN_EXTENT','DIRECTIVE_GRAMMAR','DIRECTIVE_CLASS_UNASSESSED','ENTRY_CARDINALITY','SHAPE_CARDINALITY','SHAPE_DEFINITION','ENTRY_DEFINITION','SHAPE_REFERENCE','SHAPE_RELOC_ABSENT','SHAPE_RELOC_COUNT','SHAPE_NAME_MISMATCH','REAL_COFF_DEADLINE')
}
function Assert-RCDeadline([object]$clock){
    if($null-ne$clock){Need-RC ($clock-is[Diagnostics.Stopwatch] -and $clock.IsRunning -and $clock.ElapsedMilliseconds-lt300000L) 'REAL_COFF_DEADLINE'}
}
function Match-RCBytes([byte[]]$wire,[long]$offset,[byte[]]$wanted){
    if($offset-lt0 -or $offset-gt$wire.LongLength -or $wanted.LongLength-gt($wire.LongLength-$offset)){return $false}
    for($byteIndex=0;$byteIndex-lt$wanted.Length;$byteIndex++){if($wire[$offset+$byteIndex]-ne$wanted[$byteIndex]){return $false}}
    return $true
}
function Read-RCNameSpan([byte[]]$wire,[long]$start,[long]$bound,[bool]$longName,[string]$reason,$scan){
    Need-RC ($start-ge0 -and $bound-ge1 -and $bound-le1025 -and $start-le$wire.LongLength -and $bound-le($wire.LongLength-$start)) $reason
    [long]$length=0;$terminated=$false
    while($length-lt$bound){
        if($scan.count-ge37785600L){throw 'NAME_WORK_CAP'}
        $scan.count++
        $octet=$wire[$start+$length]
        if($octet-eq0){$terminated=$true;break}
        Need-RC ($octet-ge32 -and $octet-le126) $reason
        $length++
    }
    Need-RC ($length-ge1 -and $length-le1024 -and (-not$longName -or $terminated)) $reason
    if(-not$longName -and $terminated){
        for($padIndex=$length+1;$padIndex-lt$bound;$padIndex++){
            if($scan.count-ge37785600L){throw 'NAME_WORK_CAP'}
            $scan.count++
            Need-RC ($wire[$start+$padIndex]-eq0) $reason
        }
    }
    [pscustomobject]@{offset=$start;length=$length}
}
function Read-RCLongName([byte[]]$wire,[long]$stringStart,[long]$stringBytes,[long]$reference,[string]$reason,$scan){
    Need-RC ($reference-ge4 -and $reference-lt$stringBytes) $reason
    $span=Read-RCNameSpan $wire ($stringStart+$reference) ([Math]::Min(1025L,$stringBytes-$reference)) $true $reason $scan
    return $span
}
function Read-RCSectionName([byte[]]$wire,[long]$offset,[long]$stringStart,[long]$stringBytes,$scan){
    $span=Read-RCNameSpan $wire $offset 8L $false 'SECTION_NAME' $scan
    $isLong=($wire[$offset]-eq47)
    if($isLong){
        Need-RC ($span.length-ge2 -and $span.length-le8) 'SECTION_NAME'
        [long]$reference=0
        for($digitIndex=1;$digitIndex-lt$span.length;$digitIndex++){
            $octet=$wire[$offset+$digitIndex]
            Need-RC ($octet-ge48 -and $octet-le57) 'SECTION_NAME'
            $reference=10L*$reference+($octet-48)
        }
        $span=Read-RCLongName $wire $stringStart $stringBytes $reference 'SECTION_NAME' $scan
    }
    $directiveName=[Text.Encoding]::ASCII.GetBytes('.drectve')
    $isDirective=($span.length-eq8 -and (Match-RCBytes $wire $span.offset $directiveName))
    Need-RC (-not($isLong -and $isDirective)) 'SECTION_NAME'
    $textName=[Text.Encoding]::ASCII.GetBytes(('.text'+[char]0+[char]0+[char]0))
    [pscustomobject]@{longName=$isLong;directive=$isDirective;textExact=(-not$isLong -and (Match-RCBytes $wire $offset $textName))}
}
function Read-RCSymbolName([byte[]]$wire,[long]$offset,[long]$stringStart,[long]$stringBytes,$scan){
    if([BitConverter]::ToUInt32($wire,[int]$offset)-eq0){
        [long]$reference=[BitConverter]::ToUInt32($wire,[int]($offset+4))
        return (Read-RCLongName $wire $stringStart $stringBytes $reference 'SYMBOL_NAME' $scan)
    }
    return (Read-RCNameSpan $wire $offset 8L $false 'SYMBOL_NAME' $scan)
}
function Read-RCDirective([byte[]]$wire,[long]$offset,[long]$extent,[object]$clock=$null){
    Need-RC ($null-ne$wire -and $extent-ge1 -and $extent-le65536 -and $offset-ge0 -and $offset-le$wire.LongLength -and $extent-le($wire.LongLength-$offset)) 'DIRECTIVE_EXTENT'
    [long]$stop=$offset+$extent;[long]$cursor=$offset
    if($extent-ge3 -and $wire[$offset]-eq239 -and $wire[$offset+1]-eq187 -and $wire[$offset+2]-eq191){$cursor+=3}
    for($scanIndex=$cursor;$scanIndex-lt$stop;$scanIndex++){
        if(($scanIndex-band1023)-eq0){Assert-RCDeadline $clock}
        $octet=$wire[$scanIndex]
        Need-RC ($octet-eq9 -or ($octet-ge32 -and $octet-le126)) 'DIRECTIVE_TEXT'
    }
    [string[]]$libraryNames=@('kernel32','advapi32','oldnames','msvcrt','msvcprt','vcruntime','ucrt')
    [string[]]$mismatchKeys=@('_MSC_VER','_ITERATOR_DEBUG_LEVEL','RuntimeLibrary','_CRT_STDIO_ISO_WIDE_SPECIFIERS','annotate_string','annotate_vector','annotate_optional')
    [string[]]$mismatchValues=@('1900','0','MD_DynamicRelease','0','0','0','0')
    [int[]]$libraryRows=[int[]]::new(7);[int[]]$mismatchRows=[int[]]::new(7)
    [int]$tokens=0;[int]$alternates=0
    while($cursor-lt$stop){
        if(($cursor-band1023)-eq0){Assert-RCDeadline $clock}
        if($wire[$cursor]-in@(9,32)){$cursor++;continue}
        Assert-RCDeadline $clock
        [long]$wordStop=$cursor
        while($wordStop-lt$stop -and $wire[$wordStop]-notin@(9,32)){
            Need-RC ($wordStop-$cursor-lt256) 'DIRECTIVE_TOKEN_EXTENT'
            $wordStop++
        }
        Need-RC ($tokens-lt256) 'DIRECTIVE_TOKEN_COUNT'
        $tokens++
        $word=[Text.Encoding]::ASCII.GetString($wire,[int]$cursor,[int]($wordStop-$cursor))
        $cursor=$wordStop
        $match=[regex]::Match($word,'\A[-/]([A-Za-z]+):(?:"([^" ]+)"|([^" ]+))\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        Need-RC $match.Success 'DIRECTIVE_GRAMMAR'
        $option=$match.Groups[1].Value.ToUpperInvariant()
        $datum=$match.Groups[3].Value
        if($match.Groups[2].Success){$datum=$match.Groups[2].Value}
        if($option-ceq'DEFAULTLIB'){
            Need-RC ($datum-cmatch'\A[A-Za-z0-9_]+(?:\.[Ll][Ii][Bb])?\z') 'DIRECTIVE_CLASS_UNASSESSED'
            $library=$datum.ToLowerInvariant()
            if($library.EndsWith('.lib',[StringComparison]::Ordinal)){$library=$library.Substring(0,$library.Length-4)}
            [int]$libraryRole=-1
            for($libraryIndex=0;$libraryIndex-lt7;$libraryIndex++){if($library-ceq$libraryNames[$libraryIndex]){$libraryRole=$libraryIndex}}
            Need-RC ($libraryRole-ge0) 'DIRECTIVE_CLASS_UNASSESSED'
            $libraryRows[$libraryRole]++
        }elseif($option-ceq'FAILIFMISMATCH'){
            $equal=$datum.IndexOf('=')
            Need-RC ($equal-ge0 -and $equal-eq$datum.LastIndexOf('=')) 'DIRECTIVE_GRAMMAR'
            $keyName=$datum.Substring(0,$equal);$valueName=$datum.Substring($equal+1)
            [int]$mismatchRole=-1
            for($mismatchIndex=0;$mismatchIndex-lt7;$mismatchIndex++){
                if($keyName-ceq$mismatchKeys[$mismatchIndex] -and $valueName-ceq$mismatchValues[$mismatchIndex]){$mismatchRole=$mismatchIndex}
            }
            Need-RC ($mismatchRole-ge0) 'DIRECTIVE_CLASS_UNASSESSED'
            $mismatchRows[$mismatchRole]++
        }else{
            Need-RC ($word-ceq'/alternatename:_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue') 'DIRECTIVE_CLASS_UNASSESSED'
            $alternates++
        }
    }
    [int]$count=$alternates
    foreach($rowCount in $libraryRows){$count+=$rowCount}
    foreach($rowCount in $mismatchRows){$count+=$rowCount}
    Need-RC ($tokens-ge1 -and $count-eq$tokens) 'DIRECTIVE_TOKEN_COUNT'
    [pscustomobject]@{tokens=$tokens;libraryRows=$libraryRows;mismatchRows=$mismatchRows;alternates=$alternates}
}
function Assert-RCDefinition($row,$sections,[string]$reason){
    Need-RC ($row.storage-eq2 -and $row.kind-eq32 -and $row.section-gt0 -and $row.section-le$sections.Count) $reason
    $section=$sections[$row.section-1]
    Need-RC ($section.rawAt-ne0 -and $row.value-lt$section.rawSize -and ($section.flags-band32L)-ne0 -and ($section.flags-band536870912L)-ne0) $reason
}
function Read-RCClass([object]$wire,[int]$rootRole,[int]$boundRole,[object]$clock=$null){
    Need-RC ($rootRole-in@(0,1) -and $rootRole-eq$boundRole) 'ROOT_ROLE'
    Need-RC ($wire-is[byte[]] -and $wire.LongLength-ge60 -and $wire.LongLength-le16777216 -and [BitConverter]::IsLittleEndian) 'HEADER'
    Need-RC ([BitConverter]::ToUInt16($wire,0)-eq0x8664 -and [BitConverter]::ToUInt16($wire,16)-eq0 -and [BitConverter]::ToUInt16($wire,18)-eq0) 'HEADER'
    [int]$sectionCount=[BitConverter]::ToUInt16($wire,2);[long]$tableEnd=20L+40L*$sectionCount
    Need-RC ($sectionCount-ge1 -and $sectionCount-le4096 -and $tableEnd-le$wire.LongLength) 'SECTION_TABLE'
    [long]$symbolStart=[BitConverter]::ToUInt32($wire,8);[long]$symbolWide=[BitConverter]::ToUInt32($wire,12)
    Need-RC ($symbolWide-ge1 -and $symbolWide-le32768 -and $symbolStart-ge$tableEnd -and $symbolStart-le($wire.LongLength-4L) -and 18L*$symbolWide-le($wire.LongLength-$symbolStart-4L)) 'SYMBOL_EXTENT'
    [int]$symbolSlots=$symbolWide;[long]$stringStart=$symbolStart+18L*$symbolSlots
    [long]$stringBytes=[BitConverter]::ToUInt32($wire,[int]$stringStart)
    Need-RC ($stringBytes-ge4 -and $stringBytes-eq($wire.LongLength-$stringStart)) 'STRING_TERMINAL'
    $scan=[pscustomobject]@{count=0L}
    $sections=[Collections.Generic.List[object]]::new($sectionCount)
    $ranges=[Collections.Generic.List[object]]::new(2*$sectionCount)
    $directiveCount=0;$chosen=$null;$sectionLong=0;$comdat=0
    for($sectionIndex=0;$sectionIndex-lt$sectionCount;$sectionIndex++){
        Assert-RCDeadline $clock
        [long]$headerAt=20L+40L*$sectionIndex
        $named=Read-RCSectionName $wire $headerAt $stringStart $stringBytes $scan
        $row=[pscustomobject]@{
            ordinal=$sectionIndex;rawSize=[long][BitConverter]::ToUInt32($wire,[int]($headerAt+16));rawAt=[long][BitConverter]::ToUInt32($wire,[int]($headerAt+20))
            relAt=[long][BitConverter]::ToUInt32($wire,[int]($headerAt+24));lineAt=[long][BitConverter]::ToUInt32($wire,[int]($headerAt+28))
            relCount=[int][BitConverter]::ToUInt16($wire,[int]($headerAt+32));lineCount=[int][BitConverter]::ToUInt16($wire,[int]($headerAt+34))
            flags=[long][BitConverter]::ToUInt32($wire,[int]($headerAt+36));directive=$named.directive;textExact=$named.textExact
        }
        $sections.Add($row)
        if($named.longName){$sectionLong++}
        if(($row.flags-band4096L)-ne0){$comdat++}
        if($row.directive){$directiveCount++;$chosen=$row}
    }
    Need-RC ($directiveCount-eq1) 'DIRECTIVE_CARDINALITY'
    Need-RC (($chosen.flags-band512L)-ne0 -and $chosen.rawAt-ne0 -and $chosen.rawSize-ge1 -and $chosen.rawSize-le65536) 'DIRECTIVE_SHAPE'
    Need-RC ($chosen.relAt-eq0 -and $chosen.relCount-eq0 -and $chosen.lineAt-eq0 -and $chosen.lineCount-eq0) 'DIRECTIVE_RELOC'
    [long]$totalRelocations=0
    foreach($section in $sections){
        if($section.rawAt-eq0){
            Need-RC ($section.rawSize-eq0 -or ($section.flags-band128L)-ne0) 'RAW_EXTENT'
        }else{
            Need-RC ($section.rawAt-ge$tableEnd -and $section.rawAt-le$symbolStart -and $section.rawSize-le($symbolStart-$section.rawAt)) 'RAW_EXTENT'
            if($section.rawSize-ne0){$ranges.Add([pscustomobject]@{lo=$section.rawAt;hi=$section.rawAt+$section.rawSize})}
        }
        Need-RC ($section.lineAt-eq0 -and $section.lineCount-eq0) 'LINE_UNSUPPORTED'
        Need-RC (($section.flags-band16777216L)-eq0) 'RELOC_SPECIAL'
        if($section.relCount-eq0){Need-RC ($section.relAt-eq0) 'RELOC_EXTENT'}
        else{
            Need-RC ($section.relAt-ge$tableEnd -and $section.relAt-le$symbolStart -and 10L*$section.relCount-le($symbolStart-$section.relAt)) 'RELOC_EXTENT'
            Need-RC ($totalRelocations-le(131072L-$section.relCount)) 'RELOC_EXTENT'
            $totalRelocations+=$section.relCount
            $ranges.Add([pscustomobject]@{lo=$section.relAt;hi=$section.relAt+10L*$section.relCount})
        }
    }
    Need-RC ($ranges.Count-le8192) 'RAW_EXTENT'
    [long]$previous=$tableEnd
    foreach($range in @($ranges | Sort-Object -Property lo,hi)){
        Need-RC ($range.lo-ge$previous -and $range.hi-gt$range.lo) 'RAW_OVERLAP'
        $previous=$range.hi
    }
    $primaries=[bool[]]::new($symbolSlots)
    $shapePrefix=[Text.Encoding]::ASCII.GetBytes('?flitzfs_borrow_gateway_r0_compile_shape@@')
    $mainName=[Text.Encoding]::ASCII.GetBytes('main')
    $shapeCount=0;$mainCount=0;$shapeRow=$null;$mainRow=$null
    [int]$primaryCount=0;[int]$auxCount=0;[int]$slotIndex=0
    while($slotIndex-lt$symbolSlots){
        Assert-RCDeadline $clock
        [long]$symbolAt=$symbolStart+18L*$slotIndex
        [int]$aux=$wire[$symbolAt+17]
        Need-RC ($aux-le($symbolSlots-$slotIndex-1)) 'SYMBOL_AUX'
        [int]$sectionNumber=[BitConverter]::ToInt16($wire,[int]($symbolAt+12))
        Need-RC ($sectionNumber-ge-2 -and $sectionNumber-le$sectionCount) 'SYMBOL_SECTION'
        $span=Read-RCSymbolName $wire $symbolAt $stringStart $stringBytes $scan
        $primaries[$slotIndex]=$true;$primaryCount++;$auxCount+=$aux
        $isShape=($span.length-ge$shapePrefix.Length -and (Match-RCBytes $wire $span.offset $shapePrefix))
        if($isShape){Need-RC ($span.length-gt$shapePrefix.Length) 'SHAPE_NAME_SUFFIX'}
        $isMain=($span.length-eq4 -and (Match-RCBytes $wire $span.offset $mainName))
        if($isShape -or $isMain){
            $symbolRow=[pscustomobject]@{index=$slotIndex;offset=$span.offset;length=$span.length;section=$sectionNumber
                value=[long][BitConverter]::ToUInt32($wire,[int]($symbolAt+8));kind=[int][BitConverter]::ToUInt16($wire,[int]($symbolAt+14))
                storage=[int]$wire[$symbolAt+16];aux=$aux}
            if($isShape){$shapeCount++;if($shapeCount-eq1){$shapeRow=$symbolRow}}
            if($isMain){$mainCount++;if($mainCount-eq1){$mainRow=$symbolRow}}
        }
        $slotIndex+=1+$aux
    }
    Need-RC ($slotIndex-eq$symbolSlots -and $primaryCount+$auxCount-eq$symbolSlots) 'SYMBOL_AUX'
    [int[]]$widths=@(0,8,4,4,4,4,4,4,4,4,2,4,1)
    [int[]]$relocationTypes=[int[]]::new(13);[int]$selectedRelocations=0;[int]$selectedRel32=0
    foreach($section in $sections){
        for($relIndex=0;$relIndex-lt$section.relCount;$relIndex++){
            if(($relIndex-band255)-eq0){Assert-RCDeadline $clock}
            [long]$relAt=$section.relAt+10L*$relIndex
            [int]$relType=[BitConverter]::ToUInt16($wire,[int]($relAt+8))
            if($relType-eq0){$relocationTypes[0]++;continue}
            Need-RC ($relType-cnotin@(14,15,16)) 'RELOC_SPECIAL'
            Need-RC ($relType-ge1 -and $relType-le12) 'RELOC_UNSUPPORTED'
            [long]$symbolIndex=[BitConverter]::ToUInt32($wire,[int]($relAt+4))
            Need-RC ($symbolIndex-lt$symbolSlots) 'RELOC_INDEX'
            Need-RC ($primaries[$symbolIndex]) 'RELOC_AUX'
            [long]$fieldAt=[BitConverter]::ToUInt32($wire,[int]$relAt);[int]$fieldWidth=$widths[$relType]
            Need-RC ($section.rawAt-ne0 -and $section.rawSize-ge$fieldWidth -and $fieldAt-le($section.rawSize-$fieldWidth)) 'RELOC_SPAN'
            $relocationTypes[$relType]++
            if($shapeCount-eq1 -and $symbolIndex-eq$shapeRow.index){
                if($rootRole-eq1){
                    Need-RC ($relType-eq4 -and $section.textExact -and ($section.flags-band32L)-ne0 -and ($section.flags-band536870912L)-ne0) 'SHAPE_RELOC_CLASS'
                }
                $selectedRelocations++
                if($relType-eq4){$selectedRel32++}
            }
        }
    }
    [long]$relocationSum=0
    foreach($typeCount in $relocationTypes){$relocationSum+=$typeCount}
    Need-RC ($relocationSum-eq$totalRelocations) 'RELOC_EXTENT'
    $directive=Read-RCDirective $wire $chosen.rawAt $chosen.rawSize $clock
    Need-RC ($mainCount-eq$rootRole) 'ENTRY_CARDINALITY'
    Need-RC ($shapeCount-eq1) 'SHAPE_CARDINALITY'
    if($rootRole-eq0){Assert-RCDefinition $shapeRow $sections 'SHAPE_DEFINITION'}
    else{
        Assert-RCDefinition $mainRow $sections 'ENTRY_DEFINITION'
        Need-RC ($shapeRow.storage-eq2 -and $shapeRow.kind-eq32 -and $shapeRow.section-eq0 -and $shapeRow.value-eq0 -and $shapeRow.aux-eq0) 'SHAPE_REFERENCE'
        Need-RC ($selectedRelocations-gt0) 'SHAPE_RELOC_ABSENT'
        Need-RC ($selectedRelocations-eq1) 'SHAPE_RELOC_COUNT'
    }
    Assert-RCDeadline $clock
    # Offsets are private transient borrow metadata. Only the exact retained selected name
    # crosses root arrays. No symbol, section name, directive text or offset is published.
    [pscustomobject]@{
        rootRole=$rootRole;sections=$sectionCount;symbolSlots=$symbolSlots;primary=$primaryCount;aux=$auxCount;comdat=$comdat;sectionLong=$sectionLong
        relocationTypes0Through12=$relocationTypes;relocations=$totalRelocations;directiveBytes=$chosen.rawSize;directiveTokens=$directive.tokens
        libraryRows=$directive.libraryRows;mismatchRows=$directive.mismatchRows;alternateRows=$directive.alternates
        selectedNameBytes=$shapeRow.length;selectedNameOffset=$shapeRow.offset;selectedRel32=$selectedRel32;selectedIncidences=$selectedRelocations
        selectedDefinition=(1-$rootRole);selectedReference=$rootRole;mainDefinitions=$mainCount;nameByteWalk=$scan.count
        prelinkAdmission=$false
    }
}
function New-RCNameOwner{
    [pscustomobject]@{state='IDLE';bytes=$null;root0Cleared=$false;compareAttempted=$false;compared=$false;clearAttempted=$false;clearKnown=$false}
}
function Reserve-RCName($owner,[byte[]]$wire,$observation){
    Need-RC ($owner.state-ceq'IDLE' -and $null-eq$owner.bytes -and $observation.rootRole-eq0 -and -not$observation.prelinkAdmission -and $observation.selectedNameBytes-ge1 -and $observation.selectedNameBytes-le1024 -and
        $observation.selectedNameOffset-ge0 -and $observation.selectedNameOffset-le$wire.LongLength -and $observation.selectedNameBytes-le($wire.LongLength-$observation.selectedNameOffset)) 'NAME_OWNER_UNKNOWN'
    $owner.state='RESERVED'
    $owner.bytes=[byte[]]::new([int]$observation.selectedNameBytes)
    [Array]::Copy($wire,[long]$observation.selectedNameOffset,$owner.bytes,0L,[long]$observation.selectedNameBytes)
    Need-RC (Match-RCBytes $wire $observation.selectedNameOffset $owner.bytes) 'NAME_OWNER_UNKNOWN'
    $owner.state='OWNED'
}
function Mark-RCRoot0Closed($owner,[bool]$rawKnown){
    Need-RC ($owner.state-ceq'OWNED' -and -not$owner.root0Cleared -and $rawKnown) 'NAME_OWNER_UNKNOWN'
    $owner.root0Cleared=$true
}
function Compare-RCName($owner,[byte[]]$wire,$observation){
    Need-RC ($owner.state-ceq'OWNED' -and $owner.root0Cleared -and -not$owner.compareAttempted -and $observation.rootRole-eq1 -and -not$observation.prelinkAdmission) 'NAME_OWNER_UNKNOWN'
    $owner.compareAttempted=$true
    Need-RC ($owner.bytes.LongLength-eq$observation.selectedNameBytes -and (Match-RCBytes $wire $observation.selectedNameOffset $owner.bytes)) 'SHAPE_NAME_MISMATCH'
    $owner.compared=$true
}
function Close-RCName($owner,[bool]$lastRawKnown){
    Need-RC ($owner.state-ceq'OWNED' -and $owner.root0Cleared -and $lastRawKnown -and -not$owner.clearAttempted -and $owner.bytes-is[byte[]]) 'NAME_OWNER_UNKNOWN'
    $owner.state='CLEAR_PENDING';$owner.clearAttempted=$true
    [Array]::Clear($owner.bytes,0,$owner.bytes.Length)
    $owner.clearKnown=$true;$owner.bytes=$null;$owner.state='RETIRED'
}
