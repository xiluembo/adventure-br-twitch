# O .zip descompactado, em um Windows sem as ferramentas do projeto no PATH.
# Uso: instalado.ps1 <pasta descompactada>
param([Parameter(Mandatory)][string]$Pasta)
$ErrorActionPreference = "Stop"

# Só o Windows: uma DLL que falte tem de aparecer aqui, e não no computador do streamer
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
$env:LOCALAPPDATA = Join-Path $env:TEMP "usuário novo"
[Console]::OutputEncoding = $OutputEncoding = New-Object System.Text.UTF8Encoding $false
$bin = Join-Path $Pasta "bin"

function Confere($texto, $procura) {
	if (-not ($texto -join "`n").Contains($procura)) {
		throw "não achei '$procura' em:`n$($texto -join "`n")"
	}
}

$saida = "não", "casa" | & "$bin\advent.exe"
Confere $saida "Há uma lâmpada"

$saida = "ana: não", "@sair" | & "$bin\advent-chatsim.exe" --campanha "Câmara"
if ($LASTEXITCODE) { throw "advent-chatsim saiu com $LASTEXITCODE" }
Confere $saida "Campanha: Câmara"
if (-not (Test-Path "$env:LOCALAPPDATA\adventure-br\expedicoes\campanhas\campanha-01\expedicao-0001.jsonl")) {
	throw "a expedição não está na pasta do usuário"
}

# As páginas, as imagens e os sons vieram no pacote
$inicio = New-Object System.Diagnostics.ProcessStartInfo "$bin\advent-hud.exe"
$inicio.Arguments = "--pasta `"$env:TEMP\com acentuação`""
$inicio.RedirectStandardInput = $true
$inicio.UseShellExecute = $false
$jogo = [System.Diagnostics.Process]::Start($inicio)
try {
	for ($i = 0; $i -lt 15; ++$i) {
		try { $pagina = Invoke-WebRequest -UseBasicParsing http://localhost:9134/hud; break } catch { Start-Sleep 1 }
	}
	Confere $pagina.Content "<html"
	foreach ($arquivo in "imagens/locais/casa", "sons/conquista") {
		Invoke-WebRequest -UseBasicParsing "http://localhost:9134/$arquivo" | Out-Null
	}
	$jogo.StandardInput.WriteLine("@sair")
	if (-not $jogo.WaitForExit(20000)) { throw "advent-hud não fechou" }
} finally {
	if (-not $jogo.HasExited) { $jogo.Kill() }
}
if (-not (Test-Path "$env:TEMP\com acentuação\expedicao-0001.jsonl")) { throw "--pasta com acento não funcionou" }

# A conexão segura com a Twitch de verdade: os certificados vêm do Windows
$saida = & "$bin\advent-twitch.exe" --verificar --hud
$saida
if ($LASTEXITCODE) { throw "advent-twitch --verificar falhou" }

# Os atalhos acham os programas
$saida = "@sair" | & cmd /c "`"$Pasta\Ensaiar sem a Twitch.cmd`""
Confere $saida "/painel#"
"Instalação em ordem."
