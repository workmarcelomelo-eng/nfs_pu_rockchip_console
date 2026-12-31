/* The texts of this port and of the mod in Brazilian Portuguese. The game's own come from the language folder (tools/ptbr.py), and
 * both go together: without the folder, or with NFS5_LANG=en, everything stays English.
 * pu_tr(text) -> the text in the game's code page, or the same text when there is none. Never for words of the online protocol. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int fileio_set_language_pack(const char *rel);
static const char *const T[][2] = {
    /* online */
    { "online", "online" },
    { "Race other players online: quick races, with or without bots, hot pursuit and a 10 min race", "Corra online: corrida rápida, com ou sem bots, perseguição e corrida de 10 min" },
    { "Quick race", "Corrida rápida" }, { "Quick race + bots", "Corrida rápida + bots" }, { "Career tournament", "Torneio da carreira" }, { "Hot pursuit", "Perseguição" },
    { "10 min day-night", "10 min dia e noite" }, { "10 min day-night race", "Corrida de 10 min dia e noite" },
    { "STATUS", "SITUAÇÃO" }, { "Race in progress. Please wait a moment and join!", "Corrida em andamento. Aguarde um momento e entre!" }, { "Open", "Aberta" }, { "Racing", "Correndo" }, { "Full", "Lotada" },
    { "Private", "Privada" }, { "damage:", "dano:" }, { "race time:", "duração:" }, { "Choose the kind of race", "Escolha o tipo de corrida" },
    { "private lobby", "sala privada" }, { "creator only", "só o criador" }, { "Yes: nobody is asked to join, your friends need the two letters of the chat.", "Sim: ninguém é chamado, seus amigos entram com as duas letras do chat." },
    { "This is an open game. Only private lobbies are on here: make one, or join a friend's with its code.", "Este é um jogo aberto. Aqui só há salas privadas: crie uma, ou entre na de um amigo com o código." },
    { "Private lobby: %s. Its code:  %s %s   (d-pad, lower button = join, right button = back)", "Sala privada: %s. Código:  %s %s   (direcional, botão de baixo = entrar, botão da direita = voltar)" },
    { "join", "entrar" }, { "back", "voltar" }, { "Private lobby. Your friends join with this code:  %s", "Sala privada. Seus amigos entram com este código:  %s" },
    { "Could not get into the lobby.", "Não foi possível entrar na sala." }, { "The lobby could not be made private: offline.", "Não foi possível tornar a sala privada: desconectado." },
    { "You were away too long, your place in the game is gone. Please go online again.", "Você ficou fora tempo demais e perdeu o lugar no jogo. Entre online de novo." }, { "Connected again.", "Conectado de novo." },
    { "This lobby is not there any more.", "Esta sala não existe mais." }, { "Wrong code.", "Código errado." }, { "Too many wrong codes. Wait a minute.", "Muitos códigos errados. Espere um minuto." },
    { "No online play: libssl is missing.", "Sem jogo online: falta a libssl." }, { "Connection lost, reconnecting...", "Conexão perdida, reconectando..." },
    /* a room's cars */
    { "any car", "qualquer carro" }, { "no tuning", "sem preparação" }, { "same car", "mesmo carro" }, { "similar cars", "carros parecidos" }, { "similar, no tuning", "parecidos, originais" },
    { "356 only", "só 356" }, { "914 only", "só 914" }, { "944 only", "só 944" }, { "cars", "carros" }, { "cars:", "carros:" }, { "Choose which cars the players of this game can take.", "Escolha que carros os jogadores podem usar." },
    { "similar stock cars", "parecidos originais" }, { "similar tuned cars", "parecidos preparados" }, { "similar", "parecidos" }, { "similar stock", "originais" }, { "similar tuned", "preparados" },
    /* time of day */
    { "day", "dia" }, { "night", "noite" }, { "day-night", "dia e noite" }, { "time of day", "horário" }, { "Specify the time of day.", "Defina o horário da corrida" }, { "time", "horário" }, { "24 h", "24 h" },
    { "REVERSE, ", "INVERTIDA, " }, { "NIGHT", "NOITE" }, { "DAY", "DIA" },
    /* the career's extras */
    { "Demo mode is available. Do you want to open all cars and tracks for this profile? Evolution and Factory Driver will be marked as completed.", "Quer liberar todos os carros e pistas para este perfil? Os modos Evolução e Piloto de Fábrica serão marcados como concluídos." },
    { "buy best", "melhores" }, { "sell all", "vender tudo" }, { "install best", "instalar melhores" }, { "Put the best parts this car can take on the list", "Coloque na lista as melhores peças para este carro" },
    { "Put all your spare parts on the list for sale", "Coloque à venda todas as suas peças de reserva" }, { "Install the best parts you have for this car", "Instale as melhores peças que você tem para este carro" },
    { "GT3 Engine Lid", "Tampa do Motor GT3" }, { "The engine lid of the 911 GT3 with its fixed rear wing, for the 911 (996). It replaces the retractable spoiler for more rear down-force at speed.", "A tampa do motor do 911 GT3 com aerofólio fixo, para o 911 (996). Substitui o spoiler retrátil e dá mais pressão aerodinâmica traseira em alta velocidade." },
    /* hot pursuit, the 10 minute race */
    { "hot pursuit...", "perseguição..." }, { "hot pursuit", "perseguição" }, { "Race against two rivals with the police on your tail", "Corra contra dois rivais com a polícia atrás de você" },
    { "10 min race...", "10 minutos..." }, { "Full day-night cycle: the leader after 10 minutes wins", "Do dia à noite: vence quem estiver na frente após 10 minutos" }, { "10 min race (day-night cycle)", "corrida de 10 min (dia e noite)" },
    { "3 minutes", "3 minutos" }, { "10 minutes", "10 minutos" }, { "24 minutes", "24 minutos" }, { "1 hour", "1 hora" }, { "race time", "duração" }, { "The race always lasts 10 minutes.", "A corrida sempre dura 10 minutos" },
    { "Cop", "Polícia" }, { "ARRESTED", "PRESO" }, { "COPS WIN", "VENCEU" }, { "COPS LOSE", "PERDEU" },
    /* what the server says */
    { "This game is full.", "Este jogo está lotado." },
    { "This game is over.", "Este jogo já terminou." },
    { "The race did not start, the game is closed.", "A corrida não começou e o jogo foi fechado." },
    { "The creator has left, the game is closed.", "O criador saiu e o jogo foi fechado." },
    { "The game was updated. Please reload the page (F5) to play online.", "O servidor foi atualizado. Atualize o jogo para jogar online." },
    /* the rims, in the order of pu_rims_table.h */
    { "Steel disc wheel without cooling slots, from the first 356 cars. Chrome hubcap in the middle.", "Roda de aço em disco, sem aberturas de ventilação, dos primeiros 356. Calota cromada no centro." },
    { "Slotted steel wheel with a chrome baby moon hubcap, fitted to the 356 A and 356 B.", "Roda de aço com aberturas e calota cromada pequena, usada nos 356 A e 356 B." },
    { "Light race wheel of the 550 Spyder, with a slotted steel centre and an aluminium rim.", "Roda leve de corrida do 550 Spyder, com centro de aço com aberturas e aro de alumínio." },
    { "The first forged Fuchs wheel, made by Otto Fuchs for the 1967 911 S and styled by Heinrich Klie.", "A primeira roda forjada Fuchs, feita por Otto Fuchs para o 911 S de 1967 e desenhada por Heinrich Klie." },
    { "Cast ATS wheel with a black centre, known as the Cookie Cutter. Used on the 911 from 1972 and on the early 944.", "Roda fundida ATS com centro preto, conhecida como Cookie Cutter. Usada no 911 desde 1972 e nos primeiros 944." },
    { "Forged Fuchs wheel of the 911 Carrera RS 2.7, with its centre painted in a colour of the car.", "Roda forjada Fuchs do 911 Carrera RS 2.7, com o centro pintado em uma cor do carro." },
    { "Forged Fuchs wheel of the 911 Carrera RS 2.7, with its centre painted red.", "Roda forjada Fuchs do 911 Carrera RS 2.7, com o centro pintado de vermelho." },
    { "Forged Fuchs wheel of the first 911 Turbo, the 930, with a dark centre.", "Roda forjada Fuchs do primeiro 911 Turbo, o 930, com centro escuro." },
    { "Race wheel with many thin spokes and one centre nut, from the 935/78 Moby Dick.", "Roda de corrida com muitos raios finos e porca central única, do 935/78 Moby Dick." },
    { "Forged seven-spoke Fuchs wheel, known as Club Sport. Fitted to the 1988 944 Turbo S.", "Roda forjada Fuchs de sete raios, conhecida como Club Sport. Usada no 944 Turbo S de 1988." },
    { "Cast magnesium wheel of the 959 with hollow spokes and one centre nut, the first on a Porsche road car.", "Roda fundida em magnésio do 959, com raios ocos e porca central única, a primeira em um Porsche de rua." },
    { "Cast wheel with five round holes like an old telephone dial. First used on the 928, later on the 944.", "Roda fundida com cinco furos redondos, como um telefone de disco antigo. Usada primeiro no 928 e depois no 944." },
    { "Five-spoke wheel first used on the 1990 Carrera Cup race car, then on 964 road cars.", "Roda de cinco raios usada primeiro no carro da Carrera Cup de 1990 e depois nos 964 de rua." },
    { "Cup Design 93 wheel with five rounded spokes, standard on the later 928 GTS.", "Roda Cup Design 93 com cinco raios arredondados, de série nos últimos 928 GTS." },
    { "Three-piece 18-inch Speedline wheel of the 1993 911 Turbo 3.6, with a ring of small bolts on the rim.", "Roda Speedline de três peças e 18 polegadas do 911 Turbo 3.6 de 1993, com um anel de parafusos no aro." },
    { "Cup Design 93 wheel with five rounded spokes, sold with the 993 series 911.", "Roda Cup Design 93 com cinco raios arredondados, vendida com o 911 da série 993." },
    { "18-inch hollow-spoke wheel of the 993 Turbo. The spokes are friction welded to the rim to save weight.", "Roda de 18 polegadas com raios ocos do 993 Turbo. Os raios são soldados ao aro por fricção para reduzir o peso." },
    { "Twisted five-spoke wheel of the 993 Carrera 4S, painted in a colour of the car.", "Roda de cinco raios torcidos do 993 Carrera 4S, pintada em uma cor do carro." },
    { "Two-piece 17-inch Speedline wheel of the 993 Targa, with bolt heads around the edge.", "Roda Speedline de duas peças e 17 polegadas do 993 Targa, com parafusos ao redor da borda." },
    { "Race wheel with crossed spokes and one centre nut, worn by the 911 GT2 race car.", "Roda de corrida com raios cruzados e porca central única, do 911 GT2 de corrida." },
    { "Wheel with five spokes split by a slot near the rim, worn by the 1997 Boxster.", "Roda de cinco raios divididos por um corte perto do aro, do Boxster de 1997." },
    { "17-inch five-spoke wheel named Carrera, made for the first 996 series 911.", "Roda de 17 polegadas e cinco raios chamada Carrera, feita para os primeiros 911 da série 996." },
    { "Race wheel with crossed spokes and one centre nut, worn by the 1998 911 GT1.", "Roda de corrida com raios cruzados e porca central única, do 911 GT1 de 1998." },
    { "Ten thin spokes in five pairs, worn by the 1998 911 GT3 Cup race car.", "Dez raios finos em cinco pares, do 911 GT3 Cup de corrida de 1998." },
    { "17-inch wheel named Carrera 4, with five wide spokes, from the 996 Carrera 4.", "Roda de 17 polegadas chamada Carrera 4, com cinco raios largos, do 996 Carrera 4." },
    { "18-inch twisted five-spoke wheel of the 996 Turbo. The Boxster S had a similar 17-inch one.", "Roda de 18 polegadas com cinco raios torcidos do 996 Turbo. O Boxster S tinha uma parecida de 17 polegadas." },
    { "Silver version of the cast ATS Cookie Cutter, with a five-petal centre. Used on the 911 from 1972.", "Versão prateada da ATS Cookie Cutter, com centro de cinco pétalas. Usada no 911 desde 1972." },
    { "Forged Fuchs disc with seven slots at the edge, nicknamed Manhole Cover. Known from the 928 S.", "Disco forjado Fuchs com sete aberturas na borda, apelidado de Manhole Cover (tampa de bueiro). Conhecido do 928 S." },
    { "16-inch Cup Design wheel with five spokes and round openings, standard on the 968.", "Roda Cup Design de 16 polegadas com cinco raios e aberturas redondas, de série no 968." },
    { "The twisted 993 Turbo wheel in red and white, the colours of the police cars.", "A roda torcida do 993 Turbo em vermelho e branco, as cores dos carros da polícia." },
};
enum { N = sizeof T / sizeof *T };
static char *g_t[N];                                    /* set once, before the game starts */
const char *pu_tr(const char *s){
    if (g_t[0]) for (int i = 0; i < N; i++) if (!strcmp(s, T[i][0])) return g_t[i];
    return s;
}
void ptbr_init(void){
    const char *lang = getenv("NFS5_LANG"), *dir = getenv("NFS5_LANGDIR");
    if (lang && !strcmp(lang, "en")){ fprintf(stderr, "[lang] English\n"); return; }
    const int n = fileio_set_language_pack(dir && *dir ? dir : "./idioma");
    if (n <= 0){ fprintf(stderr, "[lang] no language folder: English\n"); return; }
    for (int i = N - 1; i >= 0; i--){                   /* UTF-8 -> the code page: nothing above U+00FF here */
        const unsigned char *p = (const unsigned char *)T[i][1]; char *o = malloc(strlen(T[i][1]) + 1), *q = o; if (!o) return;
        while (*p) if (*p >= 0xC2 && *p <= 0xC3 && p[1]){ *q++ = (char)((*p & 3) << 6 | (p[1] & 63)); p += 2; } else *q++ = (char)*p++;
        *q = 0; g_t[i] = o;
    }
    fprintf(stderr, "[lang] pt-BR: %d files, %d texts\n", n, N);
}
