// Simulated online's own wording (sim_online.c): the game's online tutorials and squad screens talk about other
// players, servers and an online membership. While Simulated online is on, the game reads a copy of its text file in
// which a few lines are ours instead, written for a new player who learns how the simulated squad works.
//
// Only our sentences live here, keyed by the game's table and row ids; the file itself is made at start-up from the
// player's own copy (the game's archive, or the copy a text mod serves), so nothing of the game's is shipped. The game
// reads its text files once, at start-up; the switch too is read only at start.
//
// Languages: the game keeps one text file per language, bdat/<folder>/common_ms.bdat, with the same table and row ids
// in each, and opens only the one for the language it runs in (Dutch and Portuguese read the Spanish one). Each line
// below has a text per folder, written around the game's own terms in that language (its words for squad, BLADE,
// squad tasks, material tickets, the menu names). A line with no text for a language leaves the game's own line there,
// never the English one: a player then reads the game's wording in their language rather than ours in another.
//
// The text file is a BDAT file: a header, the table offsets, then each table (its own header, columns, hash index,
// rows and last its string table; string cells hold offsets into it). A replaced line is appended to the end of its
// table's string table and the cell points there; the tables after it move down and the offsets follow.
#include "bdat_merge.h"
#include "cfg.h"
#include "host.h"
#include "platform/platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEXT_FILE "common_ms.bdat"   // bdat/<language folder>/common_ms.bdat
#define TIPS 0xA72ADBD0u      // tips and tutorial pages: one row per page (title rows, page rows)
#define SCREENS 0xD4EE20D2u   // menu and screen text

// The game's language folders, in the order of each line's texts.
enum { US, JP, FR, GE, IT, SP, KR, CN, TW, NLANGS };
static const char *const folders[NLANGS] = {"us", "jp", "fr", "ge", "it", "sp", "kr", "cn", "tw"};
_Static_assert(NLANGS == SIM_TEXT_LANGS, "host.h's SIM_TEXT_LANGS counts the folders here");

// Highlight colors as the game's own pages use them.
#define RED "[ST:col p1=red ]"
#define BLUE "[ST:col p1=lightblue ]"

// A row can have two lines: the usual one, and one with hybrid set, written instead while a co-op add-on serves a way
// into a squad (Hybrid, docs/sim-online/coop.md), when "simulated, no internet needed" holds only for the squad simulated
// online still serves (Quick Assignment's). for_world() picks exactly one of the two.
typedef struct { uint32_t table, row; const char *text[NLANGS]; int hybrid; } Line;

static const Line lines[] = {
    // Tutorial: Intro to Squads (shown by Connect to Server and Change Squad)
    {TIPS, 693422046u, {
        [US] = "Intro to Squads",
        [JP] = "スコードとは？",
        [FR] = "Escouades",
        [GE] = "Trupps",
        [IT] = "Introduzione ai gruppi",
        [SP] = "Las patrullas",
        [KR] = "스쿼드란?",
        [CN] = "特遣队是什么？",
        [TW] = "特遣隊是什麼？",
    }, 0},
    {TIPS, 1062925838u, {
        [US] = "Joining a " RED "squad" BLUE " links you with " RED "BLADEs" BLUE " across Mira.\n"
               "Your squad shares its tasks and rewards.",
        [JP] = RED "スコード" BLUE "に参加すると、ミラ各地の" RED "ブレイド隊員" BLUE "とつながります。\n"
               "スコードミッションも報酬も、メンバー全員で分かち合います。",
        [FR] = "Rejoindre une " RED "escouade" BLUE ", c'est s'allier à des " RED "agents du BLADE" BLUE "\n"
               "de tout Mira. L'escouade partage ses objectifs et ses récompenses.",
        [GE] = "In einem " RED "Trupp" BLUE " bist du mit " RED "BLADEs" BLUE " aus ganz Mira verbunden.\n"
               "Der Trupp teilt seine Truppaufgaben und Belohnungen.",
        [IT] = "Entrando in un " RED "gruppo" BLUE " ti unisci a " RED "BLADE" BLUE " di tutto Mira.\n"
               "Il gruppo condivide le sue missioni e le ricompense.",
        [SP] = "Formar parte de una " RED "patrulla" BLUE " te une a " RED "BLADE" BLUE " de todo Mira.\n"
               "La patrulla comparte sus encargos y sus recompensas.",
        [KR] = RED "스쿼드" BLUE "에 참가하면 미라 각지의 " RED "블레이드 대원" BLUE "과 연결됩니다.\n"
               "스쿼드 미션도 보수도 멤버 모두가 함께 나눕니다.",
        [CN] = "加入" RED "特遣队" BLUE "后，就能与米拉各地的" RED "异刃队员" BLUE "并肩作战。\n"
               "特遣队要务和报酬都由全体成员共享。",
        [TW] = "加入" RED "特遣隊" BLUE "後，就能與米拉各地的" RED "神劍隊員" BLUE "並肩作戰。\n"
               "特遣隊要務和報酬都由全體成員共享。",
    }, 0},
    {TIPS, 1947596136u, {
        [US] = "Your squad is simulated on this system.\nNo internet connection is needed.",
        [JP] = "スコードはこの本体の中で\n再現されています。\nインターネット通信は必要ありません。",
        [FR] = "Votre escouade est simulée\nsur ce système. Aucune connexion\nà Internet n'est nécessaire.",
        [GE] = "Dein Trupp wird auf diesem\nSystem simuliert. Eine Internet-\nverbindung ist nicht nötig.",
        [IT] = "Il tuo gruppo è simulato su\nquesto sistema. Non serve una\nconnessione a Internet.",
        [SP] = "Tu patrulla se simula en este\nsistema. No es necesaria una\nconexión a internet.",
        [KR] = "스쿼드는 이 기기 안에서\n재현되고 있습니다.\n인터넷 통신은 필요하지 않습니다.",
        [CN] = "特遣队在本机上模拟运行，\n不需要通过互联网连接。",
        [TW] = "特遣隊在本機上模擬運作，\n不需要使用網路通訊。",
    }, 0},
    {TIPS, 1947596136u, {
        [US] = "Quick Assignment's squad is simulated\non this system. Other ways to join a\nsquad come from your co-op add-on.",
        [JP] = "「すぐに始める」のスコードは\nこの本体の中で再現されています。\nほかの参加方法は協力アドオンから。",
        [FR] = "L'escouade de Mission rapide est\nsimulée sur ce système. Les autres\nviennent de votre module coop.",
        [GE] = "Der Trupp von „Sofort ausrücken“ wird\nauf diesem System simuliert. Andere\nTrupps kommen über dein Koop-Add-on.",
        [IT] = "Il gruppo di \"Inizia subito\" è simulato\nsu questo sistema. Gli altri gruppi\narrivano dal tuo add-on cooperativo.",
        [SP] = "La patrulla de \"Jugar de inmediato\"\nse simula en este sistema. Las demás\nlas ofrece tu complemento cooperativo.",
        [KR] = "'바로 시작한다'의 스쿼드는\n이 기기 안에서 재현되고 있습니다.\n다른 참가 방법은 협동 애드온에서.",
        [CN] = "“立刻开始”的特遣队在本机上模拟运行，\n其他特遣队由联机插件提供。",
        [TW] = "「立刻開始」的特遣隊在本機上模擬運作，\n其他特遣隊由連線模組提供。",
    }, 1},
    // Tutorial: Squad Tasks, pages 1 and 3 (page 2, where to check them, stays)
    {TIPS, 321346841u, {
        [US] = "Squad tasks are a short list your squad works through together.\n"
               "When time runs out, a new list replaces it. Squad mates\n"
               "chip in as they go, and your share pays Material Tickets.",
        [JP] = "スコードミッションは、仲間と手分けして進める短いリストです。\n"
               "時間が来ると新しいリストに入れ替わります。\n"
               "仲間も力になり、働きに応じてマテリアルチケットがもらえます。",
        [FR] = "Les objectifs escouade forment une courte liste à se partager. Une\n"
               "fois le temps écoulé, une autre la remplace. Vos camarades y\n"
               "travaillent aussi, et votre part vous rapporte des tickets de matériel.",
        [GE] = "Truppaufgaben sind eine kurze Liste, die dein Trupp zusammen abarbeitet.\n"
               "Ist die Zeit um, kommt eine neue. Deine Truppmitglieder\n"
               "helfen mit, und für deinen Anteil gibt es Materialtickets.",
        [IT] = "Le missioni di gruppo sono un breve elenco da dividersi. Quando il\n"
               "tempo scade, ne arriva un altro. Anche i compagni si danno da fare,\n"
               "e per la tua parte ricevi buoni materiale.",
        [SP] = "Los encargos de patrulla son una lista corta que se reparte el grupo.\n"
               "Cuando se agota el tiempo, llega otra. Tus compañeros también\n"
               "avanzan, y tu parte se paga con vales de material.",
        [KR] = "스쿼드 미션은 스쿼드가 나누어 해내는 짧은 목록입니다.\n"
               "시간이 다 되면 새 목록으로 바뀝니다. 동료도 알아서 거들며,\n"
               "내가 해낸 만큼 마테리얼 티켓을 받습니다.",
        [CN] = "特遣队要务是大家一起分担的一份简短清单。\n"
               "时间一到就会换成新的清单。\n"
               "队员们也会出力，你完成的部分可换得物料票券。",
        [TW] = "特遣隊要務是大家一起分擔的一份簡短清單。\n"
               "時間一到就會換成新的清單。\n"
               "隊員們也會出力，你完成的部分可換得物料票券。",
    }, 0},
    {TIPS, 2264848841u, {
        [US] = "Look for the squad task icon: it sits on whatever\n"
               "the list asks for. Everyone in the squad adds to the count,\n"
               "so clearing all five is a team effort!",
        [JP] = "スコードミッションサインが付いた相手や物を探しましょう。\n"
               "誰が達成しても数に入ります。力を合わせて5つとも終わらせましょう！",
        [FR] = "Cherchez l'icône d'escouade : elle signale ce que demande la liste.\n"
               "Chaque membre fait avancer le total. À vous tous\n"
               "de boucler les cinq objectifs !",
        [GE] = "Achte auf das Truppaufgaben-Symbol: Es zeigt dir, was gesucht ist.\n"
               "Jedes Truppmitglied zählt mit: Alle fünf zu schaffen, ist Teamarbeit!",
        [IT] = "Cerca l'icona di gruppo: indica ciò che chiede l'elenco. Ogni membro\n"
               "fa salire il conteggio: completare tutti e cinque\n"
               "gli obiettivi è un lavoro di squadra!",
        [SP] = "Busca el icono de patrulla: señala lo que pide la lista.\n"
               "Todos los miembros suman: ¡completar los cinco es cosa de equipo!",
        [KR] = "스쿼드 미션 사인이 붙은 대상을 찾아보세요.\n"
               "누가 해내든 함께 기록됩니다. 힘을 모아 다섯 개를 모두 끝냅시다!",
        [CN] = "留意带有特遣队要务符号的目标。\n"
               "无论谁完成都会计数，大家合力拿下全部5项吧！",
        [TW] = "留意帶有特遣隊要務符號的目標。\n"
               "無論誰完成都會計數，大家合力拿下全部5項吧！",
    }, 0},
    // Tutorial: Online Mode and Offline Mode, the membership line
    {TIPS, 2198958457u, {
        [US] = "Your squad is simulated on this system,\nso no internet connection is needed.",
        [JP] = "スコードはこの本体の中で再現されるため\nインターネット通信は必要ありません。",
        [FR] = "Votre escouade est simulée sur ce système :\naucune connexion à Internet n'est nécessaire.",
        [GE] = "Dein Trupp wird auf diesem System simuliert,\ndaher ist keine Internetverbindung nötig.",
        [IT] = "Il tuo gruppo è simulato su questo sistema,\nquindi non serve una connessione a Internet.",
        [SP] = "Tu patrulla se simula en este sistema, así\nque no es necesaria una conexión a internet.",
        [KR] = "스쿼드는 이 기기 안에서 재현되므로\n인터넷 통신은 필요하지 않습니다.",
        [CN] = "特遣队在本机上模拟运行，\n因此不需要联网。",
        [TW] = "特遣隊在本機上模擬運作，\n因此不需要連上網路。",
    }, 0},
    {TIPS, 2198958457u, {
        [US] = "Quick Assignment's squad is simulated on this\nsystem; other squads come from your co-op add-on.",
        [JP] = "「すぐに始める」のスコードは本体内で再現され、\nほかのスコードは協力アドオンから参加します。",
        [FR] = "L'escouade de Mission rapide est simulée sur\nce système ; les autres viennent du module coop.",
        [GE] = "Der Trupp von „Sofort ausrücken“ wird simuliert,\nandere Trupps kommen über dein Koop-Add-on.",
        [IT] = "Il gruppo di \"Inizia subito\" è simulato qui;\ngli altri arrivano dal tuo add-on cooperativo.",
        [SP] = "La patrulla de \"Jugar de inmediato\" se simula;\nlas demás las ofrece tu complemento cooperativo.",
        [KR] = "'바로 시작한다'의 스쿼드는 이 기기에서 재현되며,\n다른 스쿼드에는 협동 애드온으로 참가합니다.",
        [CN] = "“立刻开始”的特遣队在本机上模拟运行，\n其他特遣队由联机插件提供。",
        [TW] = "「立刻開始」的特遣隊在本機上模擬運作，\n其他特遣隊由連線模組提供。",
    }, 1},
    // Squad screen: Quick Assignment's description (the game's own name for the card stays)
    {SCREENS, 3024467750u, {
        [US] = "Team up with BLADEs from across Mira.\n"
               "Nobody in the squad will ever\n"
               "hurry you along.",
        [JP] = "ミラ各地の隊員とスコードを組みます\n"
               "急かす仲間は一人もいません",
        [FR] = "Faites équipe avec des agents du BLADE\n"
               "venus de tout Mira. Personne\n"
               "dans l'escouade ne vous pressera.",
        [GE] = "Schließ dich mit BLADEs aus ganz Mira\n"
               "zusammen. Niemand im Trupp\n"
               "drängt dich zur Eile.",
        [IT] = "Fai squadra con BLADE di tutto Mira.\n"
               "Nessuno nel gruppo ti\n"
               "metterà mai fretta.",
        [SP] = "Haz equipo con miembros de BLADE de\n"
               "todo Mira. Nadie en la patrulla\n"
               "te meterá prisa.",
        [KR] = "미라 곳곳의 대원들과 한 팀이 됩니다\n"
               "재촉하는 동료는 아무도 없습니다",
        [CN] = "与来自米拉各地的异刃队员组队。\n"
               "队里没有人会催你。",
        [TW] = "與來自米拉各地的神劍隊員組隊。\n"
               "隊裡沒有人會催你。",
    }, 0},
    // Messages
    {SCREENS, 1549847829u, {
        [US] = "Squads need online mode. To switch it on,\n"
               "open the Main Menu and pick\n"
               "Online > Connect to Server, at any time.",
        [JP] = "スコードはオンラインモードの機能です\n"
               "メインメニュー＞オンライン＞オンライン接続で\n"
               "いつでも切り替えられます",
        [FR] = "Les escouades nécessitent le mode en ligne.\n"
               "Pour l'activer, ouvrez Menu principal >\n"
               "En ligne > Connexion au serveur.",
        [GE] = "Trupps gibt es nur im Online-Modus.\n"
               "Umschalten geht jederzeit: Hauptmenü >\n"
               "Online > Server-Verbindung herstellen.",
        [IT] = "I gruppi richiedono la modalità online.\n"
               "Per attivarla, scegli quando vuoi Menu\n"
               "principale > Online > Collegati al server.",
        [SP] = "Las patrullas requieren el modo en línea.\n"
               "Actívalo cuando quieras: menú principal,\n"
               "\"En línea\" > \"Conectarse al servidor\".",
        [KR] = "스쿼드는 온라인 모드의 기능입니다\n"
               "메인 메뉴 > 온라인 > 온라인 접속을 고르면\n"
               "언제든지 전환됩니다",
        [CN] = "特遣队是在线模式的功能。\n"
               "想开启时，打开主菜单＞在线＞连接网络即可。",
        [TW] = "特遣隊是線上模式的功能。\n"
               "想開啟時，打開主選單＞線上＞連線即可。",
    }, 0},
    {SCREENS, 545504484u, {
        [US] = "In online mode, your squad and its members\nare simulated on this system. Nothing is\n"
               "uploaded or shared.",
        [JP] = "オンラインモードではスコードとメンバーが\nこの本体の中で再現されます\nデータのアップロードや公開は行われません",
        [FR] = "Lors du jeu en ligne, votre escouade\net ses membres sont simulés sur\nce système. Rien n'est envoyé\n"
               "ni partagé.",
        [GE] = "Im Online-Modus werden dein Trupp und seine\nMitglieder auf diesem System simuliert. Es\n"
               "wird nichts hochgeladen oder geteilt.",
        [IT] = "In modalità online, il gruppo e i suoi membri\nsono simulati su questo sistema. Nessun dato\n"
               "viene caricato o condiviso.",
        [SP] = "En el modo en línea, tu patrulla y sus\nmiembros se simulan en este sistema.\n"
               "No se sube ni se comparte nada.",
        [KR] = "온라인 모드에서는 스쿼드와 멤버가\n이 기기 안에서 재현됩니다\n데이터는 업로드되거나 공개되지 않습니다",
        [CN] = "在线模式下，特遣队及其成员在本机上模拟运行。\n不会上传或公开任何数据。",
        [TW] = "在線上模式下，特遣隊及其成員在本機上模擬運作。\n不會上傳或公開任何資料。",
    }, 0},
};
enum { NLINES = sizeof lines / sizeof *lines };

// The squad screen's messages, and the tutorials' "simulated, no internet needed" lines, say what simulated online does
// with a squad, so while a co-op add-on serves a way into a squad (Hybrid; docs/sim-online/coop.md) such a line keeps
// the game's own words, or gives way to its hybrid line where it has one: the options a row speaks for (1u << OPT_*),
// none of which may be another owner's for the usual line to be written; 0 for lines about none of the squad's cards.
static unsigned card_options(uint32_t table, uint32_t row) {
    const unsigned ways_in = 1u << OPT_QUICK | 1u << OPT_FRIENDS | 1u << OPT_CREATE | 1u << OPT_PASSCODE;
    if (table == TIPS)   // Intro to Squads' and the Online Mode page's "simulated on this system" lines
        return row == 1947596136u || row == 2198958457u ? ways_in : 0;
    if (table != SCREENS) return 0;
    switch (row) {
    case 1549847829u: return 1u << OPT_CONNECT;   // "squads need online mode: Connect to Server"
    case 545504484u:   // "your squad and its members are simulated": not while an add-on serves a way into a squad
        return ways_in;
    default: return 0;
    }
}

// A card's own line (its name or description), or a Squad Tasks tutorial page, says what simulated online does with
// that card or with squad tasks, so it is written only while that option is ours: the option, 0 for other lines.
static unsigned card_ours(uint32_t table, uint32_t row) {
    if (table == TIPS)   // Intro to Squads' tasks line; Squad Tasks, pages 1 and 3
        return row == 1062925838u || row == 321346841u || row == 2264848841u ? 1u << OPT_TASKS : 0;
    if (table != SCREENS) return 0;
    switch (row) {
    case 3024467750u: return 1u << OPT_QUICK;   // Quick Assignment's description
    default: return 0;
    }
}

// The line is for this run: the card it describes is ours, and either no card it speaks for is served by an add-on
// (the usual line) or one is (its hybrid line).
static int for_world(int k) {
    unsigned opts = card_options(lines[k].table, lines[k].row), mine = card_ours(lines[k].table, lines[k].row);
    int ext = 0;
    for (int o = 0; o < OPT_COUNT; o++) {
        if (mine & 1u << o && !sim_owns(o)) return 0;
        ext |= opts & 1u << o && online_owner(o) == OWN_EXT;
    }
    if (lines[k].hybrid && !sim_owns(OPT_QUICK)) return 0;   // it says Quick Assignment's squad is ours
    return lines[k].hybrid ? ext : !ext;
}

static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void wr32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }

// Bytes of a cell of each column type (the BDAT types 1..13).
static int type_size(uint8_t t) {
    static const uint8_t size[14] = {0, 1, 2, 4, 1, 2, 4, 4, 4, 4, 1, 4, 1, 2};
    return t < 14 ? size[t] : -1;
}

// in: one BDAT file; returns a new one with our lines in (malloc'd, size in *outn), *done the lines placed; NULL when
// the file isn't one this reads. texts[k] is what goes in line k's cell, NULL to leave the game's own line (pick()).
static uint8_t *apply(const uint8_t *in, size_t n, const char *const texts[NLINES], size_t *outn, int *done) {
    *done = 0;
    if (n < 16 || memcmp(in, "BDAT", 4)) return NULL;
    uint32_t count = rd32(in + 8);
    if (16 + 4ull * count > n) return NULL;
    size_t extra = 0;
    for (int i = 0; i < NLINES; i++) extra += texts[i] ? strlen(texts[i]) + 1 + 4 : 0;
    uint8_t *out = malloc(n + extra + 4ull * count + 16);
    if (!out) return NULL;
    memcpy(out, in, 16 + 4ull * count);
    size_t o = 16 + 4ull * count;
    unsigned char placed[NLINES] = {0};   // each line goes in once, so a file that repeats a table can't outgrow extra
    for (uint32_t i = 0; i < count; i++) {
        uint32_t start = rd32(in + 16 + 4 * i), end = i + 1 < count ? rd32(in + 20 + 4 * i) : (uint32_t)n;
        if (start < 16 + 4ull * count || start > end || end > n) goto bad;   // tables after the header, in order
        const uint8_t *t = in + start;
        size_t len = end - start;
        wr32(out + 16 + 4 * i, (uint32_t)o);
        int mine = 0;
        uint32_t so = 0, sl = 0;
        if (len >= 48 && !memcmp(t, "BDAT", 4) && rd32(t + 4) == 0x3004) {
            so = rd32(t + 40), sl = rd32(t + 44);
            if ((size_t)so + sl <= len && so + 5 <= len) {
                uint32_t name = rd32(t + so + 1);
                for (int k = 0; k < NLINES; k++) mine |= texts[k] && lines[k].table == name;
            }
        }
        if (!mine) {
            memcpy(out + o, t, len);
            o += len;
            continue;
        }
        // the table up to the end of its string table, then our lines after it
        uint8_t *nt = out + o;
        memcpy(nt, t, (size_t)so + sl);
        uint32_t cc = rd32(t + 8), rc = rd32(t + 12), co = rd32(t + 24), ro = rd32(t + 32), rl = rd32(t + 36);
        uint32_t name = rd32(t + so + 1), coff = 0, off = 0;
        int scol = -1;
        for (uint32_t c = 0; c < cc && (size_t)co + 3ull * c + 3 <= len; c++) {
            uint8_t ty = t[co + 3 * c];
            if (scol < 0 && (ty == 7 || ty == 11)) scol = (int)c, coff = off;
            int sz = type_size(ty);
            if (sz < 0) goto bad;
            off += (uint32_t)sz;
        }
        int keyed = cc && (size_t)co + 3 <= len && t[co] == 9;   // the first column is the row's id
        uint32_t nsl = sl;
        for (int k = 0; scol >= 0 && keyed && coff + 4 <= rl && k < NLINES; k++) {   // the string cell inside a row
            if (placed[k] || !texts[k] || lines[k].table != name) continue;
            for (uint32_t r = 0; r < rc && (size_t)ro + (r + 1ull) * rl <= so; r++) {   // rows lie before the strings
                if (rd32(t + ro + (size_t)r * rl) != lines[k].row) continue;
                size_t tl = strlen(texts[k]) + 1;
                memcpy(nt + so + nsl, texts[k], tl);
                wr32(nt + ro + (size_t)r * rl + coff, nsl);
                nsl += (uint32_t)tl;
                placed[k] = 1;
                ++*done;
                break;
            }
        }
        wr32(nt + 44, nsl);
        size_t tlen = (size_t)so + nsl;
        while (tlen % 4) nt[tlen++] = 0;
        o += tlen;
    }
    wr32(out + 12, (uint32_t)o);
    *outn = o;
    return out;
bad:
    free(out);
    return NULL;
}

// The language folder of a text file key ("bdat/jp/common_ms.bdat" -> JP), -1 for any other key. Only the game's nine
// folders count: a file we have no texts for is never ours to rebuild.
static int text_lang(const char *key) {
    if (!key || strncmp(key, "bdat/", 5)) return -1;
    for (int l = 0; l < NLANGS; l++) {
        size_t n = strlen(folders[l]);
        if (!strncmp(key + 5, folders[l], n) && key[5 + n] == '/' && !strcmp(key + 6 + n, TEXT_FILE)) return l;
    }
    return -1;
}

int sim_text_language(const char *key) {
    return sim_online_active() ? text_lang(key) : -1;   // the switch as the run started
}

// key NULL: whether our text files are wanted at all this run.
int sim_text_wanted(const char *key) {
    return key ? sim_text_language(key) >= 0 : sim_online_active();
}

// What goes in each line's cell in language lang's file: the line's text for that language when the line is for this
// run, else NULL (the game's own line stays). *missing counts the lines for this run with no text in lang.
static int pick(int lang, const char *texts[NLINES], int *missing) {
    int want = 0;
    *missing = 0;
    for (int k = 0; k < NLINES; k++) {
        int on = for_world(k);
        texts[k] = on ? lines[k].text[lang] : NULL;
        want += texts[k] != NULL;
        *missing += on && !texts[k];
    }
    return want;
}

// The rows left as the game has them because another owner serves a card they speak for: rows none of whose lines is
// for this run (a row whose hybrid line is written instead of its usual one is not left).
static int rows_left(void) {
    int n = 0;
    for (int k = 0; k < NLINES; k++) {
        int first = 1, on = 0;
        for (int j = 0; j < NLINES; j++)
            if (lines[j].table == lines[k].table && lines[j].row == lines[k].row) first &= j >= k, on |= for_world(j);
        n += first && !on;
    }
    return n;
}

// The RomFS mount the game's text file came from: sim_build.c reads the game's other files from the same one.
static char seen_mount[64];
const char *sim_text_mount(void) { return seen_mount[0] ? seen_mount : NULL; }

// The file with our lines in the language of key, made from base (a host path: a text mod's copy or merge) or,
// without one, the game's own copy from its archive, written to <profile>/sim-online/<language folder>/ and its path
// copied to out. 0 when it can't be made, or has none of our lines: the caller serves what it would have served anyway.
int sim_text_serve(const char *key, const char *mount, const char *base, char *out, size_t cap) {
    if (mount) snprintf(seen_mount, sizeof seen_mount, "%s", mount);
    int lang = text_lang(key);
    if (lang < 0) return 0;
    const RtConfig *cfg = rt_config();
    if (!cfg || !cfg->profile) return 0;
    const char *texts[NLINES];
    int missing = 0, want = pick(lang, texts, &missing), away = rows_left();
    if (!want) {
        rt_log("sim online: text: none of our lines for %s (%d without a text in it, %d rows another owner serves); "
               "the game's text stays", key, missing, away);
        return 0;
    }
    uint64_t t0 = plat_now_ms();
    char why[200] = "";
    size_t n = 0;
    uint8_t *data;
    if (base) {
        uint64_t got = 0;
        data = plat_file_read(base, &got);
        n = (size_t)got;
        if (!data) snprintf(why, sizeof why, "the mods' copy can't be read");
    } else {
        data = bdat_game_copy(mount, key, &n, why, sizeof why);
    }
    if (!data) {
        rt_log("sim online: text: %s; the game's text stays", why);
        return 0;
    }
    size_t outn = 0;
    int done = 0;
    uint8_t *patched = apply(data, n, texts, &outn, &done);
    free(data);
    if (!patched) {
        rt_log("sim online: text: %s isn't a text file this reads; the game's text stays", key);
        return 0;
    }
    char dir[1200], file[1300];
    int dw = snprintf(dir, sizeof dir, "%s/sim-online/%s", cfg->profile, folders[lang]);   // one file per language
    if (dw < 0 || (size_t)dw >= sizeof dir) {   // a profile path this long: serve what would have been served
        rt_log("sim online: text: the profile path is too long; the game's text stays");
        free(patched);
        return 0;
    }
    plat_file_mkdir_p(dir);
    int w = snprintf(file, sizeof file, "%s/" TEXT_FILE, dir);
    int ok = w > 0 && (size_t)w < sizeof file && (size_t)w < cap && plat_file_write_atomic(file, patched, outn);
    free(patched);
    if (!ok) {
        rt_log("sim online: text: %s can't be written; the game's text stays", file);
        return 0;
    }
    strcpy(out, file);
    rt_log("sim online: text: %d of %d lines ours in %s (from %s, %llu ms); %d left as the game has them (%d without a "
           "text in this language, %d rows another owner serves)", done, want, key,
           base ? "the mods' copy" : "the game's copy", (unsigned long long)(plat_now_ms() - t0), missing + away,
           missing, away);
    return 1;
}
