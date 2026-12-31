#!/usr/bin/env python3
"""The game in Brazilian Portuguese: a language folder from the player's own copy.
  python tools/ptbr.py <game folder> <out folder>
Every .loc of the game holds seven languages and this version shows the first, English. The last one is EA's own Brazilian
translation, never switched on. Here it goes into the first place, with one glossary and its mistakes corrected.
The originals are only read; the result (EA's text) is private like the rest of the game's files."""
import glob, os, re, struct, sys

def load(p):
    b = open(p, 'rb').read(); hl, _, n = struct.unpack_from('<III', b, 4); off = struct.unpack_from(f'<{n}I', b, 16)
    assert b[:4] == b'LOCH' and b[hl:hl + 4] == b'LOCI'; cnt = struct.unpack_from('<I', b, hl + 8)[0]
    ids = [struct.unpack_from('<HH', b, hl + 16 + 4 * i) for i in range(cnt)]; T = []
    for o in off:
        assert b[o:o + 4] == b'LOCL'; c = struct.unpack_from('<I', b, o + 12)[0]
        T.append([b[o + q:b.index(b'\0', o + q)].decode('cp1252') for q in struct.unpack_from(f'<{c}I', b, o + 16)])
    return b[:hl], b[hl:off[0]], ids, T
def save(p, head, index, T):
    out = bytearray(head + index); pos = []
    for t in T:
        s = b''; at = []
        for x in t: at.append(16 + 4 * len(t) + len(s)); s += x.encode('cp1252') + b'\0'
        s += b'\0' * (-len(s) % 4); pos.append(len(out))
        out += b'LOCL' + struct.pack(f'<III{len(t)}I', 16 + 4 * len(t) + len(s), 0, len(t), *at) + s
    struct.pack_into(f'<{len(T)}I', out, 16, *pos); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(out)

# the same English in the menus is always the same Portuguese
SAME = dict(l.split('|', 1) for l in '''beginner|iniciante
advanced|avançado
expert|profissional
done|pronto
ok|ok
delete|excluir
multiplayer|online
singleplayer|um jogador
s i n g l e   p l a y e r|u m   j o g a d o r
factory driver...|piloto de fábrica...
factory driver|piloto de fábrica
Factory Driver|Piloto de Fábrica
porsche chronicle...|história da Porsche...
evolution...|evolução...
parts...|peças...
parts|peças
PARTS|PEÇAS
parts / upgrades|peças / melhorias
parts description|descrição da peça
PART INVENTORY|SUAS PEÇAS
fix part|consertar peça
replace part|trocar peça
install part|instalar peça
uninstall part|remover peça
repair|consertar
REPAIR QUOTE|ORÇAMENTO DO CONSERTO
hazards|pisca-alerta
reset car|recolocar carro
stick volume|força do controle
body roll|inclinação do carro
road grip|aderência
body|carroceria
final drive|relação final
final|final
gear ratio-1st gear:|relação - 1ª marcha:
GEAR RATIO|RELAÇÃO DE MARCHAS
GEAR RATIOS|RELAÇÃO DE MARCHAS
6th gear:|6ª marcha:
5th gear:|5ª marcha:
4th gear:|4ª marcha:
3rd gear:|3ª marcha:
2nd gear:|2ª marcha:
rear:|traseira:
back|voltar
tires-front|pneus - dianteira
sway bars|barras estabilizadoras
springs|molas
maximum engine speed|rotação máxima do motor
displacement|cilindrada
engine type|tipo de motor
tachometer|conta-giros
speed units|unidade de velocidade
split time|diferença de tempo
opponent list|lista de oponentes
translucency|transparência
hud color|cor do painel
map / radar|mapa / radar
display|tela
lens flare|reflexo da lente
car chrome|cromados do carro
view distance|distância de visão
world rendering quality|qualidade do cenário
wide screen|tela larga
mip mapping|mip mapping
special FX|efeitos especiais
sky rendering|céu
triple buffer|buffer triplo
play list|lista de músicas
playing...|tocando...
speech volume|volume das vozes
engine volume|volume do motor
ambient world sounds|sons do ambiente
sound effects|efeitos sonoros
force feedback|force feedback
deadzone|zona morta
interior|interior
controller|controle
controllers|controles
default controller|controle padrão
reset defaults|restaurar padrões
predefined keys|teclas predefinidas
sign on|entrar
register|registrar
dial|discar
eject player|remover jogador
join game|entrar no jogo
game info...|informações do jogo...
game name:|nome do jogo:
GAME HOST|ANFITRIÃO
host:|anfitrião:
SERVER NAME|SERVIDOR
CHAT TEXT ENTRY FIELD|MENSAGEM
CHAT FIELD|CHAT
PING TIME|PING
direction|sentido
direction:|sentido:
DIRECTION|SENTIDO
location:|local:
location|local
LOCATION|LOCAL
location setup|ajustes do local
location setup...|ajustes do local...
location info|sobre o local
info|sobre o local
race info|sobre a corrida
race info...|sobre a corrida...
knockout race info|sobre a eliminatória
car setup|acerto do carro
car setup...|acerto do carro...
settings|ajustes
advanced settings|ajustes avançados
car compare|comparar carros
car compare...|comparar carros...
paint shop|pintura
paint shop...|pintura...
showcase|ficha técnica
showcase...|ficha técnica...
practice run|treino
test drive|test drive
forfeit|abandonar
decline|recusar
accept|aceitar
placing|colocação
difficulty|dificuldade
difficulty:|dificuldade:
restrictions:|restrições:
car restriction:|restrição de carro:
next race:|próxima corrida:
times completed:|vezes concluído:
entry fee:|inscrição:
prize money:|prêmio:
reset|restaurar
reset records|apagar recordes
available list|músicas disponíveis
play list settings|ajustes da lista
trim package|faixas
trim 1|faixa 1
trim 2|faixa 2
race number|número do carro
car price|preço do carro
car price here|preço do carro
purchase price:|valor de compra:
porsche centre|loja Porsche
used cars...|carros usados...
new cars...|carros novos...
random car|carro aleatório
statistics|estatísticas
STATS AT A GLANCE|RESUMO
chassis & drivetrain|chassi e transmissão
CHASSIS & DRIVETRAIN|CHASSI E TRANSMISSÃO
chassis and drivetrain|chassi e transmissão
peer to peer IP|IP ponto a ponto
peer to peer - IP|IP ponto a ponto
peer to peer - modem|modem ponto a ponto
LAN games|jogos na rede local
internet games|jogos pela internet
ip address|endereço IP
team profiles|perfis da equipe
briefing|instruções
enter name:|nome do jogador:
select user:|escolha o jogador:
SELECT USER:|ESCOLHA O JOGADOR:
SELECT YOUR DRIVER:|ESCOLHA SEU PILOTO:
create player|criar jogador
display on/off|mostrar painel
look behind|olhar para trás
look forward|olhar para a frente
look right|olhar para a direita
look left|olhar para a esquerda
steer right|virar à direita
steer left|virar à esquerda
right turn signal|seta para a direita
left turn signal|seta para a esquerda
shift up|subir marcha
shift down|reduzir marcha
accelerate|acelerar
brake|frear
transmission|câmbio
transmission type|tipo de câmbio
transmission:|câmbio:
gearbox|caixa de câmbio
automatic|automático
manual|manual
STEERING - TOE IN|DIREÇÃO - CONVERGÊNCIA
SHOCKS - TRAVEL|AMORTECEDORES - CURSO
SHOCKS - STIFFNESS|AMORTECEDORES - RIGIDEZ
SHOCKS - RIDE HEIGHT|AMORTECEDORES - ALTURA
BRAKE BALANCE|BALANÇO DOS FREIOS
TIRE PRESSURE|PRESSÃO DOS PNEUS
DOWNFORCE|PRESSÃO AERODINÂMICA
REAR|TRASEIRA
FRONT|DIANTEIRA
HANDLING|DIRIGIBILIDADE
TOP SPEED|VEL. MÁXIMA
acceleration (0-60 mph)|aceleração (0-60 mph)
clear all|limpar tudo
rotating|giratório
car icon|ícone do carro
configuration|configuração
backwards|voltar
forwards|avançar
random order|ordem aleatória
continuous play|em sequência
heavy|intenso
light|leve
package 1|modelo 1
keypad minus|tecla - (numérico)
keypad plus|tecla + (numérico)
escape|esc
tab|tab
toggle map mode|mudar tipo de mapa
hide pause menu|esconder menu de pausa
custom...|personalizar...
Junior Test Driver|Piloto de Testes Júnior
French Farmland|Campos da França
Alcazar Loop|Circuito de Alcazar
Please enter game name:|Digite o nome do jogo:
Please enter new control...|Aperte o novo controle...
Please enter decal number|Digite o número do carro
Sorry, that game is full.|Desculpe, este jogo está lotado.
The game is full.|Este jogo está lotado.
none found|nenhum encontrado
FACTORY STOCK|ORIGINAL DE FÁBRICA
Game control already in use.|Este controle já está em uso.
The user name and/or password you specified is invalid.|Nome de usuário ou senha inválidos.
Sorry, your persona is already in use, please enter another:|Este nome já está em uso. Digite outro:
You have been ejected from the game.|Você foi removido do jogo.
The host of this game is running a different version.|O anfitrião usa outra versão do jogo.
The server is running a different version.  You will need to update your game.|O servidor usa outra versão. Você precisa atualizar o jogo.
The auto-patch file has become corrupted. Please re-install the game into an empty directory if you want to play internet multiplayer.|O arquivo de atualização está corrompido. Reinstale o jogo em uma pasta vazia para jogar pela internet.
Please enter the offer price for the car:|Digite o preço de venda do carro:
Sorry, you currently do not have enough credits to purchase that car.|Desculpe, você não tem créditos suficientes para comprar este carro.
You have been offered %d for your %s. Your asking price was %d. Do you accept?|Ofereceram %d pelo seu %s. Você pediu %d. Aceita a oferta?
Are you sure you want to delete this replay file?|Tem certeza de que quer apagar este replay?
Are you sure you wish to exit to system?|Tem certeza de que quer sair do jogo?
Are you sure you want to forfeit this tournament?|Tem certeza de que quer abandonar este torneio?
Are you sure?|Tem certeza?
Your car does not meet the restrictions for this tournament.|Seu carro não atende às restrições deste torneio.
%s selected the %s. You will need to download this car to Race.|%s escolheu o %s. Você precisa baixar este carro para correr.
You selected the %s. You will need to download this car to Race.|Você escolheu o %s. Precisa baixar este carro para correr.
there was an error trying to delete that player|ocorreu um erro ao excluir este jogador
there was an error trying to create that player|ocorreu um erro ao criar este jogador
there was an error trying to load that player|ocorreu um erro ao carregar este jogador
You have already completed Factory Driver. If you would like to play Factory Driver again, please create a new character.|Você já completou o modo Piloto de Fábrica. Para jogar de novo, crie um novo jogador.
A new version of the game is available. Would you like to download it now?|Há uma nova versão do jogo. Quer baixar agora?
space|espaço
none|nenhum
None|Nenhum
REPAIR QUOTE|ORÇAMENTO
shadow mapping|sombras
play list|músicas
1st gear:|1ª:
split time|diferença
body roll|inclinação
stop pause camera rotation|parar câmera na pausa
wheel base|entre-eixos
view distance|alcance visual
Alcazar Loop|Alcazar
game info...|sobre o jogo...
eat the time|contra o relógio
modem setup|ajustes do modem
TRANSACTION LIST|TRANSAÇÕES
PERFORMANCE DATA|DESEMPENHO
performance data|desempenho
decrease map size|diminuir mapa
increase map size|aumentar mapa
sway bars|estabilizadoras
STATUS|ESTADO
available list|disponíveis
DOWNFORCE|AERODINÂMICA
STEERING - TOE IN|CONVERGÊNCIA
FACTORY STOCK|DE FÁBRICA
DAMAGE STATUS|DANOS
look left|olhar à esquerda
look right|olhar à direita
look forward|olhar à frente
player car|seu carro
length|compr.
Test Driver|Piloto de Testes
6th gear:|6ª:
5th gear:|5ª:
4th gear:|4ª:
3rd gear:|3ª:
2nd gear:|2ª:'''.split('\n'))
# one text of its own place
ONE = { 581: '%s: (sussurra para %s) %s', 2550: 'PEÇAS DISPONÍVEIS PARA %s', 2551: 'LISTA DE PEÇAS', 2553: 'PEÇAS DO JOGADOR', 2560: 'ESTABILIZADORAS',
 5010: 'Transmissão de 5 Velocidades', 5012: 'Transmissão de 6 Velocidades', 5014: 'Câmbio de Relação Curta', 5032: 'Amortecedores Reforçados', 5034: 'Amortecedores Rebaixados', 5040: 'Barra Estabilizadora Leve', 5042: 'Barra Estabilizadora Rígida', 5044: 'Barra Estabilizadora Extrarrígida',
 5050: 'Para-lamas em Fibra de Carbono', 5058: 'Para-lamas em Fibra de Vidro', 5098: 'ECU de Desempenho', 5112: 'Corpo de Borboleta de Alto Desempenho', 5192: 'Corpo de Borboleta Padrão', 5124: 'Pneus Padrão', 5126: 'Pneus Reforçados', 5144: 'Para-choques Padrão',
 5532: 'Os Amortecedores Reforçados são projetados para resistir a maiores abusos. São mais duráveis que os amortecedores padrão, mas de desempenho um pouco menor.', 5534: 'Os Amortecedores Rebaixados têm um desempenho um pouco melhor que os padrão, mas são muito menos duráveis. São recomendados apenas para uso leve.',
 5540: 'Uma Barra Estabilizadora Leve reduz a inclinação da carroceria nas curvas, favorecendo a dirigibilidade.', 5542: 'Uma Barra Estabilizadora Rígida reduz bastante a inclinação da carroceria nas curvas.', 5544: 'A Extrarrígida é a barra mais rígida disponível. Ela praticamente elimina a inclinação da carroceria nas curvas, mas aumenta bastante o desgaste dos pneus. É recomendado melhorar os pneus ao mesmo tempo.',
 5586: 'Um carburador um pouco maior no lugar do padrão, para quem busca um pequeno ganho de desempenho: 10-20 hp.', 5588: 'Projetado para um aumento considerável no desempenho: um carburador maior é instalado e o motor é regulado de novo. O ganho costuma ser de 20-40 hp.',
 5612: 'Substitui o corpo de borboleta padrão por um maior, que leva mais ar ao motor. É esperado um ganho modesto de 15-20 hp.', 5614: 'Um Injetor de Combustível de Alto Desempenho injeta mais combustível em toda a faixa de rotação. Com uma mistura mais rica, o desempenho do motor aumenta.', 5626: 'Os Pneus Reforçados duram mais que os pneus padrão, porém oferecem menor desempenho. São recomendados apenas para provas de resistência.', 5692: 'O corpo de borboleta padrão já vem de fábrica, instalado pela Porsche.',
 1005: 'Seja piloto de testes na fábrica da Porsche e prove que é o melhor', 1006: 'Corra contra outros jogadores pela internet ou rede local',
 1015: 'Escolha um torneio ou evento de clube', 1016: 'Escolha um torneio ou evento de clube para correr', 1017: 'Veja informações da corrida e dos locais, e conheça o percurso no treino',
 1024: 'Ajuste o comportamento do carro', 1026: 'Compre um carro no mercado de usados', 1025: 'Compre um carro novo na loja da Porsche', 1027: 'Compre peças e veja as que você já tem',
 1029: 'Faça consertos detalhados, com orçamento', 1030: 'Faça os consertos escolhidos pelo custo mostrado', 1032: 'Aumente o ajuste', 1033: 'Diminua o ajuste', 1034: 'Teste o carro com os novos ajustes',
 1048: 'Mostre as suas peças', 1049: 'Mostre o dano e o desgaste das peças', 1054: 'Mostre as suas peças', 1057: 'Remova tudo da lista de transações', 1059: 'Faça as transações da lista', 1067: 'Mostre as missões concluídas, para jogar de novo',
 1075: 'Digite o nome da sua conta', 1076: 'Digite a sua senha', 1077: 'Entre no servidor do jogo', 1080: 'Saia da tela de login', 1120: 'Digite o telefone do jogo em que quer entrar', 1138: 'Conecte ao endereço IP para entrar em um jogo', 1139: 'Digite o endereço IP do jogo em que quer entrar',
 1156: 'Corra uma única corrida', 1157: 'Corra em circuito: o último de cada volta é eliminado', 1158: 'Corra em várias pistas: o último de cada corrida é eliminado',
 1195: 'Defina como frear', 1199: 'Defina como subir marcha', 1200: 'Defina como reduzir marcha', 1201: 'Defina como recolocar o carro na pista', 1206: 'Defina como ligar ou desligar os faróis', 1208: 'Defina como ligar ou desligar o pisca-alerta',
 1214: 'Ajuste a força do controle', 1217: 'Ajuste a sensação do motor', 1218: 'Ajuste a sensação de aderência', 1219: 'Ajuste a inclinação do carro nas curvas', 1227: 'Ligue ou desligue a câmera grande angular', 1232: 'Defina o nível de detalhes do cenário', 1233: 'Defina a distância de visão', 1235: 'Defina o tipo de efeito dos faróis',
 1236: 'Ligue ou desligue o reflexo da lente', 1240: 'Escolha o arranjo do painel', 1241: 'Escolha velocímetro analógico, digital ou nenhum', 1242: 'Escolha a unidade de velocidade', 1243: 'Escolha conta-giros analógico, digital ou nenhum', 1244: 'Defina como o dano aparece no painel', 1245: 'Defina como o mapa ou radar aparece no painel', 1251: 'Escolha a cor do painel',
 1255: 'Ligue ou desligue os freios ABS', 1256: 'Ligue ou desligue o controle de tração', 1257: 'Escolha a capota aberta ou fechada', 1258: 'Defina sentido, tráfego e outros ajustes da pista', 1260: 'Pinte o interior e o exterior do carro', 1263: 'Escolha um número de dois dígitos para o carro', 1264: 'Escolha entre seis modelos de faixas', 1265: 'Escolha a cor da primeira faixa', 1266: 'Escolha a cor da segunda faixa',
 1275: 'Defina o sentido da pista e se ela é espelhada', 1278: 'Ligue ou desligue as colisões entre os carros', 1290: 'Tocar', 1292: 'Parar', 1294: 'Ajuste o volume do ambiente', 1300: 'Ajuste a sensibilidade dos controles analógicos', 1302: 'Volte todos os controles ao padrão', 1303: 'Defina como ligar a seta da direita', 1307: 'Defina a transparência do painel', 1309: 'Ajuste ajudas de direção, câmbio, dano e capota',
 1500: 'não', 1501: 'sim', 1509: 'fechada', 1510: 'aberta', 10319: 'total: 30:37 m:s        faixa: 03:15 m:s', 10317: 'tocando...', 11102: 'traseira', 11104: 'traseira', 11106: 'arranjo', 11007: 'salvar', 12405: 'carregar jogo', 13604: 'sobre o local', 14207: 'peças', 15702: 'u m   j o g a d o r',
 18000: 'Magri', 19002: 'o belo carro de corrida de 1978, o 935 Moby Dick', 19003: 'que acontecerá no Circuito de Mônaco.', 19004: 'Para isso, basta vencer a próxima corrida,', 19006: 'Você vai enfrentar os melhores pilotos do ramo,', 19005: 'Você ganhou a chance de levar', 19001: 'VOCÊ CHEGOU À ERA DOURADA!' }
VERB = dict(x.split('>') for x in '''Cria/edita>Crie ou edite,Ativa/desativa>Ligue ou desligue,Liga/desliga>Ligue ou desligue,Ligar/desligar>Ligue ou desligue,Cria>Crie,Remove>Remova,Seleciona>Escolha,Selecione>Escolha,Carrega>Carregue,Aumenta>Aumente,Diminui>Diminua,Restaura>Restaure,Desinstala>Remova,Instala>Instale,Compra>Compre,Mostra>Mostre,Vende>Venda,Executa>Execute,Execute>Faça,Limpa>Limpe,Sai>Saia,Retira>Retire,Especifica>Defina,Especifíca>Defina,Especifique>Defina,Disca>Disque,Conecta>Conecte,Entra>Entre,Entrar>Entre,Modifica>Altere,Configura>Ajuste,Visualiza>Veja,Visualize>Veja,Ajusta>Ajuste,Aplica>Aplique,Conserta>Conserte,Volta>Volte,Apaga>Apague,Avança>Avance,Retrocede>Retroceda,Define>Defina,Reconfigura>Volte,Compara>Compare,Corre>Corra,Jogue>Corra,Jogar>Corra,Faça um test drive com o carro>Faça um test drive no carro'''.split(','))
FIX = [(r'aberto à todos', 'aberto a todos'), (r'irá por a prova', 'irá pôr à prova'), (r'sua Porsche para', 'seu Porsche para'), (r'recebe se prêmio', 'recebe seu prêmio'), (r'1980\.Controle', '1980. Controle'), (r'xtendido', 'stendido'), (r'consegue o tempo de', 'consegue bater o tempo de'), (r'à Dieter', 'a Dieter'), (r'você foi conseguiu', 'você conseguiu'), (r'Você é não passa', 'Você não passa'), (r'vai provar isto', 'vai provar isso'), (r'Piloto de Teste s', 'Pilotos de Testes'), (r'Pilotos de Teste\b', 'Pilotos de Testes'), (r'entendeu\?\.', 'entendeu?'), (r'^Ei %s, Dieter está fora a', 'Ei, Dieter está fora a'), (r"d' Azur", "d'Azur"), (r'se uniu a equipe', 'se uniu à equipe'), (r'ter certeza de não arranhá', 'cuidar para não arranhá'), (r'Apenas tenha certeza de não', 'Só tome cuidado para não'), (r'[Rr]ecém lançado', 'recém-lançado'), (r'\bRally\b', 'Rali'), (r'\brally\b', 'rali'), (r'bem vindos', 'bem-vindos'), (r'boas vindas', 'boas-vindas'), (r'faz tudo', 'faz-tudo'), (r'Alguns acessórios são', 'Algumas peças são'), ('mais do que bem-vindos', 'mais do que bem-vindas'),
 (r'\b[Vv]ibra de Vidro', 'Fibra de Vidro'), ('Fibra Vidro', 'Fibra de Vidro'), (r'\bum um\b', 'um'), ('Pára-', 'Para-'), (r'pneus stock', 'pneus padrão'), (r'entre10', 'entre 10'), (r'(\d)hp\b', r'\1 hp'), ('Semi-Profissiona', 'Semiprofissiona'), ('#(?=\\d)', 'Nº'), (r'painel em Fibra', 'jogo de para-lamas em Fibra'), (r'no modelos', 'nos modelos'), (r'Ele não têm', 'Ele não tem'), (r'Low Rider tem', 'Low Rider têm'), (r'pneus Padrão já vem', 'pneus padrão já vêm'), (r'(A suspensão padrão) já vêm', r'\1 já vem'), (r'S - 90', 'S-90'), (r'superior a do', 'superior à do'), (r'superior a dos', 'superior à dos'), (r'é otimizada pela aceleração ao custo', 'favorece a aceleração ao custo'), (r'é otimizada para velocidades limites ao custo', 'favorece a velocidade máxima ao custo'), (r'Transmissão (\d) Velocidades', r'Transmissão de \1 Velocidades'),
 (r'\bPo favor\b', 'Por favor'), (r'\bpor favor escolha\b', 'por favor, escolha'), (r'\bapra\b', 'para'), (r'\bser ser\b', 'ser'), ('trabalhoto', 'trabalho'), (r'lado à lado', 'lado a lado'), (r'ponto à ponto', 'ponto a ponto'), (r'\bseu a venda\b', 'seu à venda'), ('“A Venda”', '“À Venda”'),
 (r'\bheim\?', 'hein?'), (r'eu posso dizer que muito', 'isso eu posso dizer'), (r'a pista à você', 'a pista a você'), (r'gostaria falar', 'gostaria de falar'), (r'Demo do o', 'Demo do'), ('multi-jogador', 'multijogador'), ('CONTRA MÃO', 'CONTRAMÃO'), ('INVENTARIO', 'INVENTÁRIO'), ('policia', 'polícia'), (r'\bmi/h\b', 'mph'), ('HORA DO RALLY', 'TEMPO DO RALI'),
 (r'^NAME$', 'NOME'), (r'missões Completadas', 'missões concluídas'), (r'Piloto da [Ff]ábrica', 'Piloto de Fábrica'), (r'piloto da fábrica', 'piloto de fábrica'), (r'configurações do controlador', 'configurações dos controles'), (r'\b(\w+)  +(\w)', r'\1 \2')]
UI = [(r'acessórios\b', 'peças'), (r'joysticks análogos', 'controles analógicos'), (r'\bdeletar\b', 'excluir'), (r'brecar', 'frear'), (r'transmissão automática ou manual', 'câmbio automático ou manual'), (r'chassis\b', 'chassi'), (r'^estilo (\d+)$', r'modelo \1'), (r'seta para (direita|esquerda)', r'seta para a \1'), (r'(olhar|virar) para (direita|esquerda)', r'\1 para a \2'), (r' +…', '...'), ('…', '...'),
 ('como padrão', 'ao padrão'), (r'HUD', 'painel'), (r'hud\b', 'painel'), (r'qual posição de câmera usar para a Câmera', 'a posição da câmera'), ('Entre com', 'Digite'), (r'(jogo) do %s', r'\1 de %s'), ('Entre em sua garagem para reparar', 'Entre na garagem para consertar'), (r'Seu? conserto', 'conserto'), (r'\bao custo apresentado', 'pelo custo mostrado'), ('gráficos gerais', 'gerais dos gráficos'), ('do que deseja', 'de que quer'), ('competição de dois', 'corrida de dois'), ('em os seis tipos', 'entre os seis tipos'), ('meio ambiente', 'ambiente')]
HUD = { 13: 'transm.', 14: 'direção', 16: 'suspensão', 18162: 'TEMPO DO RALI', 18101: 'Espaço para continuar', 18103: 'fechar o jogo', 18133: 'Recordes da Pista', 18135: 'Resumo da Missão', 18157: 'Sobre a Corrida', 18172: 'tempo limite', 18184: 'Este controle já está em uso.', 18185: 'Você foi removido do jogo.', 18186: 'Nome de usuário ou senha inválidos.', 18188: 'Este nome já está em uso. Digite outro:', 18189: 'O anfitrião usa outra versão do jogo.', 18190: 'Você está prestes a abandonar a corrida.', 18131: 'Teste de Habilidade', 18132: 'Classificação do Torneio', 18134: 'Piloto de Fábrica' }

def text(i, en, pt, hud):
    skip = 6000 <= i < 6500
    if not en: return pt if hud is None else ''
    if hud is None: return pt.rstrip() or en                       # a car's data
    if 'DO NOT' in en or 'translate' in en.lower() or 'cheat' in en.lower(): return en
    if not pt.strip(): pt = en
    if skip: return pt
    ui = not hud and (i < 2000 or i >= 10000)
    if hud and i in HUD: return HUD[i]
    if not hud and i in ONE: return ONE[i]
    if ui and en in SAME: return SAME[en]
    if ui and 2 < len(en) < 40 and en.strip() in SAME: return SAME[en.strip()]
    pt = pt.strip()
    for a, b in FIX: pt = re.sub(a, b, pt)
    if ui:
        if 1000 <= i < 1400:
            for v in sorted(VERB, key=len, reverse=True):
                if pt.startswith(v + ' '): pt = VERB[v] + pt[len(v):]; break
            pt = re.sub(r'\.$', '', pt)
        for a, b in UI: pt = re.sub(a, b, pt)
    return pt
def main(game, out):
    n = 0
    files = glob.glob(os.path.join(game, 'FEData/Locale/*.loc')) + [os.path.join(game, 'GameData/DashHud/hud.loc')]
    for f in files:
        head, index, ids, T = load(f); base = os.path.basename(f).lower(); kind = None if base not in ('festrings.loc', 'hud.loc') else base == 'hud.loc'
        T[0] = [text(ids[k][0], T[0][k], T[6][k], kind) for k in range(len(T[0]))];
        save(os.path.join(out, os.path.relpath(f, game)), head, index, T); n += 1
    print(n, 'files')
if __name__ == '__main__': main(*sys.argv[1:3])
