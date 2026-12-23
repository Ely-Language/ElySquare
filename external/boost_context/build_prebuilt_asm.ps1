param(
    [string]$Clang = "clang",
    [string]$OutDir = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
if ([string]::IsNullOrWhiteSpace($OutDir)) {
    $OutDir = Join-Path $root "prebuilt"
}

$targets = @(
    @{
        Name = "x86_64-w64-windows-gnu"
        Format = "COFF-x86-64"
        Sources = @(
            "jump_x86_64_ms_pe_clang_gas.S",
            "make_x86_64_ms_pe_clang_gas.S",
            "ontop_x86_64_ms_pe_clang_gas.S"
        )
        Objects = @("jump_fcontext.o", "make_fcontext.o", "ontop_fcontext.o")
    },
    @{
        Name = "aarch64-w64-windows-gnu"
        Format = "COFF-ARM64"
        Sources = @(
            "jump_arm64_aapcs_pe_armclang.S",
            "make_arm64_aapcs_pe_armclang.S",
            "ontop_arm64_aapcs_pe_armclang.S"
        )
        Objects = @("jump_fcontext.o", "make_fcontext.o", "ontop_fcontext.o")
    },
    @{
        Name = "x86_64-unknown-linux-musl"
        Format = "ELF-x86-64"
        Sources = @(
            "jump_x86_64_sysv_elf_gas.S",
            "make_x86_64_sysv_elf_gas.S",
            "ontop_x86_64_sysv_elf_gas.S"
        )
        Objects = @("jump_fcontext.o", "make_fcontext.o", "ontop_fcontext.o")
    },
    @{
        Name = "aarch64-unknown-linux-musl"
        Format = "ELF-ARM64"
        Sources = @(
            "jump_arm64_aapcs_elf_gas.S",
            "make_arm64_aapcs_elf_gas.S",
            "ontop_arm64_aapcs_elf_gas.S"
        )
        Objects = @("jump_fcontext.o", "make_fcontext.o", "ontop_fcontext.o")
    }
)

$asmDir = Join-Path $root "src\asm"
foreach ($target in $targets) {
    $targetDir = Join-Path $OutDir $target.Name
    New-Item -ItemType Directory -Force $targetDir | Out-Null
    for ($i = 0; $i -lt $target.Sources.Count; ++$i) {
        $src = Join-Path $asmDir $target.Sources[$i]
        $obj = Join-Path $targetDir $target.Objects[$i]
        & $Clang -c -target $target.Name $src -o $obj
        if ($LASTEXITCODE -ne 0) {
            throw "Clang failed to assemble $($target.Sources[$i]) for $($target.Name) (exit $LASTEXITCODE)"
        }
        Write-Host "assembled $($target.Name): $($target.Objects[$i])"
    }
}

$manifest = [ordered]@{
    version = 1
    compiler = "LLVM/Clang 22.1.8"
    targets = [ordered]@{}
}
foreach ($target in $targets) {
    $manifest.targets[$target.Name] = [ordered]@{
        format = $target.Format
        objects = $target.Objects
        sources = $target.Sources
    }
}
$json = $manifest | ConvertTo-Json -Depth 8
[System.IO.File]::WriteAllText((Join-Path $OutDir "manifest.json"), $json,
    (New-Object System.Text.UTF8Encoding($false)))
Write-Host "wrote $(Join-Path $OutDir 'manifest.json')"
