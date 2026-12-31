# O .zip descompactado, em um Windows sem as ferramentas do projeto no PATH.
# Uso: instalado.ps1 <pasta descompactada>
param([Parameter(Mandatory)][string]$Pasta)
$ErrorActionPreference = "Stop"

# Só o Windows: uma DLL que falte tem de aparecer aqui, e não no computador do streamer
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
$env:LOCALAPPDATA = Join-Path $env:TEMP "usuário novo"
$utf8 = New-Object System.Text.UTF8Encoding $false
[Console]::OutputEncoding = $utf8
[Console]::InputEncoding = $utf8 # sem isto, o que vai para um programa começa com um BOM
$bin = Join-Path $Pasta "bin"

function Confere($texto, $procura) {
	if (-not ($texto -join "`n").Contains($procura)) {
		throw "não achei '$procura' em:`n$($texto -join "`n")"
	}
}

# Os bytes vão direto, sem a conversão do PowerShell
function Inicia($programa, $opcoes) {
	$inicio = New-Object System.Diagnostics.ProcessStartInfo $programa, $opcoes
	$inicio.RedirectStandardInput = $inicio.RedirectStandardOutput = $true
	$inicio.StandardOutputEncoding = $utf8
	$inicio.UseShellExecute = $false
	[System.Diagnostics.Process]::Start($inicio)
}

function Escreve($processo, $linhas) {
	$bytes = $utf8.GetBytes(($linhas -join "`n") + "`n")
	$processo.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
	$processo.StandardInput.BaseStream.Flush()
}

function Executa($programa, $opcoes, $linhas) {
	$processo = Inicia $programa $opcoes
	Escreve $processo $linhas
	$processo.StandardInput.Close()
	$processo.StandardOutput.ReadToEnd()
	$processo.WaitForExit()
	$script:codigo = $processo.ExitCode
}

$saida = Executa "$bin\advent.exe" "" ("não", "casa")
Confere $saida "Há uma lâmpada"

$saida = Executa "$bin\advent-chatsim.exe" '--campanha "Câmara"' ("ana: não", "@sair")
if ($codigo) { throw "advent-chatsim saiu com $codigo" }
$campanha = "$env:LOCALAPPDATA\adventure-br\expedicoes\campanhas\campanha-01"
Confere (Get-Content -Raw -Encoding UTF8 "$campanha\campanha.json") "Câmara"
if (-not (Test-Path "$campanha\expedicao-0001.jsonl")) { throw "a expedição não está na pasta do usuário" }

# As páginas, as imagens e os sons vieram no pacote
$jogo = Inicia "$bin\advent-hud.exe" "--pasta `"$env:TEMP\com acentuação`""
try {
	for ($i = 0; $i -lt 15; ++$i) {
		try { $pagina = Invoke-WebRequest -UseBasicParsing http://localhost:9134/hud; break } catch { Start-Sleep 1 }
	}
	Confere $pagina.Content "<html"
	foreach ($arquivo in "imagens/locais/casa", "sons/conquista") {
		Invoke-WebRequest -UseBasicParsing "http://localhost:9134/$arquivo" | Out-Null
	}
	Escreve $jogo "@sair"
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
$saida = Executa "$env:SystemRoot\System32\cmd.exe" "/c `"`"$Pasta\Ensaiar sem a Twitch.cmd`"`"" "@sair"
Confere $saida "/painel#"
"Instalação em ordem."
