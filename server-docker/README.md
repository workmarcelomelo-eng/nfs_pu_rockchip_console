# Servidor online próprio (Docker)

Precisa de: Docker com o plugin compose, um DDNS apontando para a VM e as portas TCP 80 e 443 abertas e livres.

1. Copie o `nfs5.car` do seu jogo (`FEData/Data/nfs5.car`) para `data/FEData/Data/`. É dado do jogo: não publique.
2. `cp .env.example .env` e ponha o seu endereço em `DOMAIN`.
3. `docker compose up -d --build`
4. Confira `https://SEU-ENDERECO/status`.

No console, em `/roms/ports/nfs5/nfs5.cfg`: `NFS5_SERVER=SEU-ENDERECO`. Apague a linha para voltar ao servidor oficial.

Registro: `docker compose logs -f online`. Parar: `docker compose down` (as salas ficam guardadas por pouco tempo).
`data/cars.json` nivela os bots pelo carro dos jogadores e faz valer a regra de carros da sala. Gere com `tools/cars_json.cpp` (o comando
está no começo do arquivo) a partir do seu jogo; também não publique. Sem ele, os bots correm todos com o mesmo carro.

## Se as portas 80 e 443 já têm dono
`compose.duckdns.yml`: só a porta 8443, com o certificado validado pelo DuckDNS. No `.env`: `DOMAIN` e `DUCKDNS_TOKEN`.
`docker compose -f compose.duckdns.yml up -d --build`; no console, `NFS5_SERVER=SEU-ENDERECO:8443`.
`compose.proxy.yml`: só o servidor, sem HTTPS, para ficar atrás do proxy de outra máquina (`LISTEN` no `.env`).
