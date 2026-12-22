#Requires -Version 5.1
<#
.SYNOPSIS
    Converts catalogs created by VVV 1.5 or older to the format used by the
    current VVV.

.DESCRIPTION
    Old catalogs use the Firebird 2 on-disk structure (ODS 11). Firebird 5,
    which the current VVV uses, cannot open it. This script backs the old
    catalog up with the Firebird 2.5 engine bundled in firebird-2.5 and
    restores the backup with the Firebird 5 tools in firebird-5. Several
    catalogs can be converted in one run; each output is verified, and one
    failing catalog does not stop the others.

    Everything the script needs is in this folder, so the folder can be copied
    to another machine and used there without installing anything.

    The original catalogs are opened read-only (the backup and the row-count
    queries never write to them). The new catalogs are written next to the old
    ones as <name>-fb5.vvv unless a different name is given. Row counts of all
    VVV tables are compared before a result is kept.

    The new catalog is flagged read-only: that is the storage format of VVV 2.0
    (catalogs are stored read-only; VVV clears the flag transparently for an
    editing session and sets it again on close). Flagged catalogs are opened by
    VVVdroid on Android without ever modifying the file, so no file sync is
    triggered by reading. Pass -KeepReadWrite to leave the output read-write
    (only needed with app versions that cannot toggle the flag yet).

.PARAMETER Catalog
    One or more old catalogs. Wildcards are supported, e.g.
    "D:\Catalogs\drives.vvv" or "D:\Catalogs\*.vvv".

.PARAMETER Output
    Path for the new catalog when converting a single catalog (-Output).
    Without it every new catalog gets the default name next to its source.
    Cannot be combined with more than one input.

.PARAMETER Force
    Overwrite the output file if it already exists.

.EXAMPLE
    .\convert-old-catalog.cmd "D:\Catalogs\drives.vvv"

.EXAMPLE
    .\convert-old-catalog.cmd "D:\Catalogs\drives.vvv" "D:\Catalogs\drives-new.vvv"

.EXAMPLE
    .\convert-old-catalog.cmd "D:\Catalogs\drives.vvv" -Output "D:\Catalogs\new-drives.vvv"

.EXAMPLE
    .\convert-old-catalog.cmd "D:\Catalogs\*.vvv"
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0, ValueFromRemainingArguments = $true)]
    [string[]]$Catalog,

    [string]$Output,

    [switch]$Force,

    [switch]$KeepReadWrite
)

$ErrorActionPreference = 'Stop'

$script:Tables = @(
    'VOLUMES',
    'PATHS',
    'FILES',
    'FILES_AUDIO_METADATA',
    'VIRTUAL_PATHS',
    'VIRTUAL_FILES',
    'SERVICE'
)

$Root     = $PSScriptRoot
$Fb25Dir  = Join-Path $Root 'firebird-2.5'
$Fb5Dir   = Join-Path $Root 'firebird-5'
$WorkDir  = $null
$ExitCode = 0

function Read-OdsVersion {
    param([string]$Path)

    $stream = [System.IO.File]::Open(
        $Path,
        [System.IO.FileMode]::Open,
        [System.IO.FileAccess]::Read,
        [System.IO.FileShare]::ReadWrite)
    try {
        $header = New-Object byte[] 20
        $read = $stream.Read($header, 0, $header.Length)
    }
    finally {
        $stream.Dispose()
    }

    if ($read -ne 20 -or $header[0] -ne 1) {
        return $null
    }

    # Offset 18: ODS version, little-endian. Bit 0x8000 marks a valid value,
    # the low byte is the major version, bits 8-14 are the minor version.
    $raw = [System.BitConverter]::ToUInt16($header, 18)
    return [pscustomobject]@{
        Raw   = $raw
        Major = [int]($raw -band 0x00FF)
        Minor = [int](($raw -band 0x7F00) -shr 8)
    }
}

function Invoke-Native {
    param(
        [string]$Exe,
        [string[]]$Arguments,
        [string]$WorkingDirectory
    )

    # Native tools write progress and errors to stderr. With
    # ErrorActionPreference = Stop that would turn into a terminating error,
    # so handle the exit code ourselves.
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        Push-Location -LiteralPath $WorkingDirectory
        try {
            $lines = @(& $Exe @Arguments 2>&1 | ForEach-Object { $_.ToString() })
            $code = $LASTEXITCODE
        }
        finally {
            Pop-Location
        }
    }
    finally {
        $ErrorActionPreference = $previous
    }

    return [pscustomobject]@{
        ExitCode = $code
        Lines    = $lines
    }
}

function Show-ToolOutput {
    param([string[]]$Lines)

    foreach ($line in $Lines) {
        if ($line -ne '') {
            Write-Host "  $line"
        }
    }
}

function Get-TableCounts {
    param(
        [string]$Isql,
        [string]$EngineDirectory,
        [string]$Database,
        [string]$SqlDirectory
    )

    $counts = @{}

    foreach ($table in $script:Tables) {
        $sqlFile = Join-Path $SqlDirectory ('count-' + $table + '.sql')
        Set-Content -LiteralPath $sqlFile -Value ("select count(*) from $table;") -Encoding ASCII
        try {
            $run = Invoke-Native $Isql @(
                '-q',
                '-user', 'SYSDBA',
                '-password', 'masterkey',
                $Database,
                '-i', $sqlFile
            ) $EngineDirectory
        }
        finally {
            Remove-Item -LiteralPath $sqlFile -Force -ErrorAction SilentlyContinue
        }

        # The count is the only line that consists of digits only. Tables that
        # do not exist in an old catalog produce an error and are skipped.
        foreach ($line in $run.Lines) {
            if ($line -match '^\s*(\d+)\s*$') {
                $counts[$table] = [int64]$Matches[1]
            }
        }
    }

    return $counts
}

function Format-Count {
    param($Value)

    if ($null -eq $Value) {
        return '(missing)'
    }
    return $Value.ToString()
}

function Get-SqlNumber {
    # runs a query returning one number and returns it ($null if it fails)
    param(
        [string]$Isql,
        [string]$EngineDirectory,
        [string]$Database,
        [string]$SqlDirectory,
        [string]$Query
    )

    $sqlFile = Join-Path $SqlDirectory 'read-number.sql'
    Set-Content -LiteralPath $sqlFile -Value $Query -Encoding ASCII
    try {
        $run = Invoke-Native $Isql @(
            '-q',
            '-user', 'SYSDBA',
            '-password', 'masterkey',
            $Database,
            '-i', $sqlFile
        ) $EngineDirectory
    }
    finally {
        Remove-Item -LiteralPath $sqlFile -Force -ErrorAction SilentlyContinue
    }

    foreach ($line in $run.Lines) {
        if ($line -match '^\s*(\d+)\s*$') {
            return [int]$Matches[1]
        }
    }
    return $null
}

function Update-SchemaVersion {
    # The gbak restore recreates the schema of the old catalog. Apply the
    # upgrade scripts (the ones the app would run on first open) with the
    # bundled Firebird 5 isql, so the new catalog is current and the app does
    # not have to write into it the first time it opens it.
    param(
        [string]$Target,
        [string]$WorkDir
    )

    $isql = Join-Path $Fb5Dir 'isql.exe'
    $updateDb = Join-Path $Root 'vvv-struct-update.fdb'
    if (-not (Test-Path -LiteralPath $updateDb)) {
        Write-Host 'vvv-struct-update.fdb is missing next to this script: the catalog keeps the schema of the old one.'
        return
    }

    $version = Get-SqlNumber $isql $Fb5Dir $Target $WorkDir 'select DB_VERSION from SERVICE;'
    if ($null -eq $version) {
        Write-Host 'Could not read the catalog schema version: skipping the schema upgrade.'
        return
    }
    $maxVersion = Get-SqlNumber $isql $Fb5Dir $updateDb $WorkDir 'select max(VERSION_NUMBER) from UPDATE_SCRIPTS;'
    if ($null -eq $maxVersion -or $maxVersion -le $version) {
        Write-Host "The catalog schema (version $version) is already current."
        return
    }

    Write-Host "Updating the catalog schema (from version $version to $maxVersion)..."
    $upgradeFile = Join-Path $WorkDir 'upgrade.sql'
    Set-Content -LiteralPath $upgradeFile -Value '' -Encoding ASCII

    for ($v = $version + 1; $v -le $maxVersion; $v++) {
        $extractFile = Join-Path $WorkDir 'extract-upgrade.sql'
        $scriptFile = Join-Path $WorkDir 'script.sql'
        # isql appends to an existing output file: remove the previous script
        Remove-Item -LiteralPath $scriptFile -Force -ErrorAction SilentlyContinue
        Set-Content -LiteralPath $extractFile -Encoding ASCII `
            -Value "set heading off;`nselect cast(SCRIPT_CODE as varchar(32765)) from UPDATE_SCRIPTS where VERSION_NUMBER = $v;"
        $extract = Invoke-Native $isql @(
            '-q',
            '-user', 'SYSDBA',
            '-password', 'masterkey',
            $updateDb,
            '-i', $extractFile,
            '-o', $scriptFile
        ) $Fb5Dir
        if ($extract.ExitCode -ne 0) {
            Show-ToolOutput $extract.Lines
            Write-Host "Could not read the upgrade script for version ${v}: the catalog keeps its schema version."
            return
        }
        if (-not (Test-Path -LiteralPath $scriptFile)) {
            continue
        }
        # isql pads the column to its declared width
        $body = (Get-Content -LiteralPath $scriptFile -Raw).Trim()
        if ($body -eq '') {
            continue
        }
        if ($body -match '(?im)^\s*((create\s+or\s+alter|create|alter|recreate)\s+procedure|execute\s+block)') {
            # PSQL statements contain semicolons of their own: isql only sends
            # them as one statement when the terminator is changed
            Add-Content -LiteralPath $upgradeFile -Encoding ASCII -Value 'SET TERM ^;'
            Add-Content -LiteralPath $upgradeFile -Encoding ASCII -Value $body
            Add-Content -LiteralPath $upgradeFile -Encoding ASCII -Value '^'
            Add-Content -LiteralPath $upgradeFile -Encoding ASCII -Value 'SET TERM ;^'
        }
        else {
            Add-Content -LiteralPath $upgradeFile -Encoding ASCII -Value $body
        }
        Add-Content -LiteralPath $upgradeFile -Encoding ASCII -Value "UPDATE SERVICE SET DB_VERSION = $v;"
    }

    Add-Content -LiteralPath $upgradeFile -Encoding ASCII -Value 'COMMIT;'
    $apply = Invoke-Native $isql @(
        '-q',
        '-user', 'SYSDBA',
        '-password', 'masterkey',
        $Target,
        '-i', $upgradeFile
    ) $Fb5Dir
    if ($apply.ExitCode -ne 0) {
        Show-ToolOutput $apply.Lines
        Write-Host 'The schema upgrade failed: the catalog works, the app will upgrade it on first open.'
        return
    }
    Write-Host "  schema version is now $(Get-SqlNumber $isql $Fb5Dir $Target $WorkDir 'select DB_VERSION from SERVICE;')"
}

function Invoke-Conversion {
    # converts one catalog; returns 'OK' or 'SKIPPED' (for catalogs that are
    # already in the new format) on success, 'ERROR' on failure
    param(
        [string]$Source,
        [string]$Target
    )

    $WorkDir = $null
    try {
        $sourceItem = Get-Item -LiteralPath $Source

        $ods = Read-OdsVersion $Source
        if ($null -eq $ods) {
            throw "This is not a Firebird database: $Source"
        }
        if ($ods.Major -ge 13) {
            Write-Host "This catalog is already in the new format (ODS $($ods.Major).$($ods.Minor)), nothing to do:"
            Write-Host "  $Source"
            return 'SKIPPED'
        }
        if ($ods.Major -eq 12) {
            throw "This catalog was created by Firebird 3 (ODS 12), not by VVV 1.5 or older. This converter handles ODS 10 and 11."
        }
        if ($ods.Major -lt 10) {
            throw "This catalog uses ODS $($ods.Major).$($ods.Minor), which is older than VVV 1.5 and not supported by this converter."
        }

        if ([string]::Equals($Source, $Target, [System.StringComparison]::OrdinalIgnoreCase)) {
            throw "The output path is the input catalog: $Target"
        }

        $targetDirectory = [System.IO.Path]::GetDirectoryName($Target)
        if (-not (Test-Path -LiteralPath $targetDirectory -PathType Container)) {
            throw "The target folder does not exist: $targetDirectory"
        }

        if (Test-Path -LiteralPath $Target) {
            if (-not $Force) {
                throw "The target already exists: $Target`nPass -Force to overwrite it, or choose another name."
            }
        }

        # The work folder holds the backup and the restored database; the gbak
        # backup and the row-count queries open the original catalog read-only.
        # Roughly the backup size plus the new catalog size is needed, so reserve
        # twice the catalog size to be safe.
        try {
            $drive = New-Object System.IO.DriveInfo ([System.IO.Path]::GetPathRoot($targetDirectory))
            $required = [int64]($sourceItem.Length * 2)
            if ($drive.AvailableFreeSpace -lt $required) {
                throw ("Not enough free space in {0}: {1:N0} MB needed, {2:N0} MB available." -f `
                    $drive.Name, ($required / 1MB), ($drive.AvailableFreeSpace / 1MB))
            }
        }
        catch [System.ArgumentException] {
            # UNC paths and similar cannot be queried; let the tools report errors.
        }

        Write-Host "Old catalog: $Source (ODS $($ods.Major).$($ods.Minor))"
        Write-Host "New catalog: $Target"
        Write-Host ''

        $WorkDir = Join-Path $targetDirectory ('.vvv-convert-' + [System.Guid]::NewGuid().ToString('N'))
        New-Item -ItemType Directory -Path $WorkDir | Out-Null

        $workBackup = Join-Path $WorkDir 'catalog.fbk'
        $workResult = Join-Path $WorkDir 'result.vvv'

        Write-Host 'Backing up with Firebird 2.5...'
        $backupWatch = [System.Diagnostics.Stopwatch]::StartNew()
        $backup = Invoke-Native (Join-Path $Fb25Dir 'gbak.exe') @(
            '-b', '-g',
            $Source,
            $workBackup,
            '-user', 'SYSDBA',
            '-password', 'masterkey'
        ) $Fb25Dir
        $backupWatch.Stop()
        if ($backup.Lines.Count -gt 0) {
            Show-ToolOutput $backup.Lines
        }
        if ($backup.ExitCode -ne 0) {
            throw "The Firebird 2.5 backup failed (gbak exit code $($backup.ExitCode))."
        }
        Write-Host ("  backup {0:N0} MB in {1:N0} s" -f ((Get-Item -LiteralPath $workBackup).Length / 1MB), $backupWatch.Elapsed.TotalSeconds)

        Write-Host 'Restoring with Firebird 5...'
        $restoreWatch = [System.Diagnostics.Stopwatch]::StartNew()
        $restore = Invoke-Native (Join-Path $Fb5Dir 'gbak.exe') @(
            '-c',
            '-page_size', '8192',
            $workBackup,
            $workResult,
            '-user', 'SYSDBA',
            '-password', 'masterkey'
        ) $Fb5Dir
        $restoreWatch.Stop()
        if ($restore.Lines.Count -gt 0) {
            Show-ToolOutput $restore.Lines
        }
        if ($restore.ExitCode -ne 0) {
            throw "The Firebird 5 restore failed (gbak exit code $($restore.ExitCode))."
        }
        Write-Host ("  restored {0:N0} MB in {1:N0} s" -f ((Get-Item -LiteralPath $workResult).Length / 1MB), $restoreWatch.Elapsed.TotalSeconds)

        # the backup is not needed anymore: free its space before row-count verification
        Remove-Item -LiteralPath $workBackup -Force -ErrorAction SilentlyContinue

        Write-Host 'Comparing row counts...'
        $oldCounts = Get-TableCounts (Join-Path $Fb25Dir 'isql.exe') $Fb25Dir $Source $WorkDir
        $newCounts = Get-TableCounts (Join-Path $Fb5Dir 'isql.exe') $Fb5Dir $workResult $WorkDir

        $rows = @()
        $mismatch = $false
        foreach ($table in $script:Tables) {
            $old = $oldCounts[$table]
            $new = $newCounts[$table]
            if ($null -eq $old -and $null -eq $new) {
                continue
            }
            if ($null -eq $old -or $null -eq $new -or $old -ne $new) {
                $mismatch = $true
            }
            $rows += [pscustomobject]@{
                Table  = $table
                Before = (Format-Count $old)
                After  = (Format-Count $new)
            }
        }

        Write-Host ''
        Write-Host (($rows | Format-Table -AutoSize | Out-String).TrimEnd())
        Write-Host ''

        if ($mismatch) {
            throw 'The row counts differ. The new catalog was not written.'
        }

        if (Test-Path -LiteralPath $Target) {
            Remove-Item -LiteralPath $Target -Force
        }
        Move-Item -LiteralPath $workResult -Destination $Target

        Update-SchemaVersion -Target $Target -WorkDir $WorkDir

        # VVV 2.0 stores catalogs flagged read-only: the apps then open them
        # without writing a single byte (no re-sync churn). This is the last
        # write the new catalog ever needs until it is edited in VVV.
        if (-not $KeepReadWrite) {
            Write-Host 'Flagging the new catalog read-only...'
            $flag = Invoke-Native (Join-Path $Fb5Dir 'gfix.exe') @(
                '-user', 'SYSDBA',
                '-password', 'masterkey',
                '-mode', 'read_only',
                $Target
            ) $Fb5Dir
            if ($flag.ExitCode -ne 0) {
                Show-ToolOutput $flag.Lines
                throw "The new catalog was written but could not be flagged read-only (gfix exit code $($flag.ExitCode)). Use -KeepReadWrite to skip this step."
            }
        }
        else {
            Write-Host 'Leaving the new catalog read-write (-KeepReadWrite).'
        }

        Write-Host "Done: $Target"
        Write-Host 'The original catalog was not modified.'
        return 'OK'
    }
    catch {
        Write-Host ''
        Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
        return 'ERROR'
    }
    finally {
        if ($null -ne $WorkDir -and (Test-Path -LiteralPath $WorkDir)) {
            Remove-Item -LiteralPath $WorkDir -Recurse -Force -ErrorAction SilentlyContinue
        }
    }
}

try {
    # resolves one command line input (an exact path or a wildcard pattern)
    # into catalog file paths; resolution errors are counted in the
    # script:NotFound counter and do not stop the other inputs
    function Resolve-CatalogInput {
        param([string]$Entry)

        $found = @(Get-Item -LiteralPath $Entry -ErrorAction SilentlyContinue)
        if ($found.Count -eq 0) {
            # no exact match: support wildcards such as "D:\Catalogs\*.vvv"
            $found = @(Get-Item -Path $Entry -ErrorAction SilentlyContinue)
        }
        if ($found.Count -eq 0) {
            Write-Host ''
            Write-Host "ERROR: catalog not found: $Entry" -ForegroundColor Red
            $script:NotFound++
            return
        }
        foreach ($item in $found) {
            if ($item.PSIsContainer) {
                Write-Host ''
                Write-Host "ERROR: not a file: $($item.FullName)" -ForegroundColor Red
                $script:NotFound++
                continue
            }
            $item.FullName
        }
    }

    if (-not (Test-Path -LiteralPath $Fb25Dir -PathType Container)) {
        throw "The folder firebird-2.5 is missing next to this script: $Fb25Dir"
    }
    if (-not (Test-Path -LiteralPath $Fb5Dir -PathType Container)) {
        throw "The folder firebird-5 is missing next to this script: $Fb5Dir"
    }

    if ($Catalog.Count -gt 1 -and -not [string]::IsNullOrWhiteSpace($Output)) {
        throw 'The output path can only be given when converting a single catalog. Remove it and every new catalog gets its <name>-fb5.vvv default name.'
    }

    $NotFound = 0
    $Failed = 0
    $sources = @($Catalog | ForEach-Object { Resolve-CatalogInput $_ })

    if ($sources.Count -eq 0) {
        throw 'No catalog files were found in the given input.'
    }

    $index = 0
    $converted = 0
    $skipped = 0
    foreach ($source in $sources) {
        $index++
        Write-Host ''
        Write-Host ('=' * 72)
        Write-Host ("Catalog {0} of {1}: {2}" -f $index, $sources.Count, $source)
        Write-Host ('=' * 72)

        # compute the output name fresh for every input; note that PowerShell
        # variable names are case-insensitive, so "=$Target" must not be used
        # as a "read the output param" idiom here
        $targetPath = ''
        if (-not [string]::IsNullOrWhiteSpace($Output)) {
            $targetPath = $Output
        }
        else {
            $targetPath = Join-Path ([System.IO.Path]::GetDirectoryName($source)) ([System.IO.Path]::GetFileNameWithoutExtension($source) + '-fb5.vvv')
        }
        $targetPath = [System.IO.Path]::GetFullPath($targetPath)

        $status = Invoke-Conversion -Source $source -Target $targetPath
        if ($status -eq 'OK') { $converted++ }
        elseif ($status -eq 'SKIPPED') { $skipped++ }
        else { $Failed++ }
    }
}
catch {
    Write-Host ''
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
    $Failed++
}
finally {
    # Firebird writes firebird.log into its engine folder. The trimmed runtime
    # logs an ICU load warning there (VVV catalogs do not use ICU collations),
    # so remove the file to keep the distribution folder clean.
    foreach ($engineDir in @($Fb25Dir, $Fb5Dir)) {
        Remove-Item -LiteralPath (Join-Path $engineDir 'firebird.log') -Force -ErrorAction SilentlyContinue
    }
}

if ($sources.Count -gt 0) {
    $notConverted = $Failed + $NotFound
    if ($notConverted -eq 0) {
        Write-Host ("Summary: {0} catalogs were converted successfully." -f $sources.Count)
    }
    else {
        Write-Host ("Summary: {0} catalogs were converted successfully, {1} could not be converted." -f ($sources.Count - $notConverted), $notConverted)
    }
}

exit $(if ($Failed -gt 0 -or $NotFound -gt 0) { 1 } else { 0 })
