#!/bin/sh
# Os programas instalados, em uma máquina sem nada do projeto. Usa o curl.
# SEM_TWITCH=1 pula a conexão com a Twitch de verdade.
set -eu

HOME=$(mktemp -d)
export HOME PATH="$PATH:/usr/games"
unset XDG_DATA_HOME XDG_CONFIG_HOME
cd "$HOME"

expect() { # expect <texto> <arquivo>
	grep -q -- "$1" "$2" || { echo "não achei \"$1\" em:"; cat "$2"; exit 1; }
}

if command -v advent4 > /dev/null; then
	printf 'não\ncasa\n' | advent4 > saida.txt || true
	expect "Há uma lâmpada" saida.txt
fi

printf 'ana: não\n@sair\n' | advent-chatsim > saida.txt
expect "Expedição nº 1" saida.txt
test -f "$HOME/.local/share/adventure-br/expedicoes/expedicao-0001.jsonl"

# As páginas, as imagens e os sons vieram no pacote
mkfifo teclado
advent-hud --pasta "$HOME/com acentuação" --porta 9134 < teclado > saida.txt &
exec 3> teclado
for _ in 1 2 3 4 5 6 7 8 9 10; do
	curl --noproxy localhost -sf http://localhost:9134/hud > pagina.txt && break
	sleep 1
done
expect "<html" pagina.txt
curl --noproxy localhost -sf http://localhost:9134/imagens/locais/casa > /dev/null
curl --noproxy localhost -sf http://localhost:9134/sons/conquista > /dev/null
echo @sair >&3
exec 3>&-
wait

if [ -z "${SEM_TWITCH:-}" ]; then
	advent-twitch --verificar --hud > saida.txt || { cat saida.txt; exit 1; }
	cat saida.txt
	expect "ok      Eventos do chat" saida.txt
fi
echo "Instalação em ordem."
