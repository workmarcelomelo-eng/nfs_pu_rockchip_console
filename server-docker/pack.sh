#!/usr/bin/env bash
# Makes out/nfs5-server.tar.gz for the VM. Without the game's data: nfs5.car is copied to the VM by hand.
set -euo pipefail
cd "$(dirname "$0")/.."; t=out/nfs5-server; rm -rf "$t"; mkdir -p "$t/online" "$t/data/FEData/Data"
cp server-docker/{Dockerfile,compose.yml,compose.proxy.yml,compose.duckdns.yml,Dockerfile.caddy,Caddyfile.duckdns,Caddyfile,.env.example,README.md} "$t/"; cp web/online/*.mjs "$t/online/"; cp LICENSE "$t/"; cp -r licenses "$t/"
tar -czf out/nfs5-server.tar.gz -C out nfs5-server; tar -tzf out/nfs5-server.tar.gz
