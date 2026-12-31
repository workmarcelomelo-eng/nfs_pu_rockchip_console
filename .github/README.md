# NFS PU para consoles Rockchip

*Need for Speed: Porsche Unleashed* (2000) rodando nativo em consoles portáteis com chip Rockchip, por recompilação estática para Linux ARM64. Sem emulador de PC, sem Wine e sem box64.

É um fork de [12dm1/nfs5-web](https://github.com/12dm1/nfs5-web), o port do jogo para navegador. O ramo `main` acompanha o original; o port para console fica no ramo `rg52-mini`.

> **Não há nada do jogo aqui**: nem executável, nem arquivos, nem programa pronto. Você monta tudo com a sua própria cópia. Sem vínculo com a Electronic Arts.

## Onde funciona

| Console | Sistema | Situação |
|---|---|---|
| AISLPC RG52 Mini (RK3562) | ROCKNIX | Testado |
| AISLPC RG52 Mini (RK3562) | dArkOS | O lançador já prevê, falta testar |
| Outros Rockchip de 64 bits | - | Não testado |

## O que tem

- Vídeo em OpenGL ES, som e controles do console, em 1280x720.
- Menus, avisos e textos da corrida em português do Brasil.
- Online como convidado, em salas privadas com código de 2 letras. Dá para alternar entre um servidor seu e o do projeto original.
- Menu do port (**Select + X**): limite de FPS, nível gráfico, mostradores de FPS e ping, servidor online.
- **Select + R3** abre o teclado na tela e **Select + Start** fecha o jogo.

## Como montar

Você precisa de:

- O jogo em inglês para PC com a atualização oficial **v3.5** (`Porsche.exe` de 2.129.965 bytes; o SHA-256 está no [README original](../README.md#what-you-need)).
- Linux ou WSL com Python 3, `aarch64-linux-gnu-gcc` e `g++`, e as bibliotecas arm64 `libsdl2-dev` e `libgles-dev`.

```sh
pip install -r requirements.txt
python3 tools/ptbr.py "/caminho/do/jogo" out/pt-BR     # menus em português (opcional)
PY=python3 package/pack.sh "/caminho/do/jogo/Porsche.exe"   # gera out/nfs5-rg52mini.zip
```

Para o pacote já sair com o seu servidor online: `SERVER=seu-endereco:8443 package/pack.sh`.

O zip contém código gerado a partir do jogo. **É para uso próprio: não publique.**

## Como instalar

1. Extraia o zip na pasta `ports` do cartão (`NFS PU.sh` e a pasta `nfs5`).
2. Copie o conteúdo da pasta do jogo instalado no PC para `nfs5/gamedata`.
3. Atualize a lista de jogos e abra **NFS PU** em Ports.

Botões, idioma, online e solução de problemas: [package/LEIA-ME.txt](../package/LEIA-ME.txt).

## Servidor online próprio

Receita em Docker em [server-docker](../server-docker/README.md).

## Pastas do port

- `linux/`: vídeo, som, controles, rede, menu e textos em português.
- `package/`: lançador e montagem do pacote.
- `server-docker/`: servidor online.
- `tools/ptbr.py`: tradução dos menus a partir dos arquivos do seu jogo.

## Créditos e licença

- [nfs5-web](https://github.com/12dm1/nfs5-web), a base de tudo.
- [nfsu2-web](https://github.com/th0mk/nfsu2-web), de th0mk, e [NFSU2Recomp](https://github.com/TalhaMudo/NFSU2Recomp), de Talha Müderrisoğlu, de onde vieram o método e o conversor.
- Letras do menu: DejaVu Sans Bold ([licença](../licenses/dejavu-fonts.txt)).
- Port para console: workmarcelomelo-eng, com ajuda do Claude Code.

Licença MIT, veja [LICENSE](../LICENSE). O jogo pertence à Electronic Arts e não faz parte deste repositório.
