#include <assert.h>
#include <graphx.h>
#include "art.h"

#define RGB gfx_RGBTo1555
static const uint16_t palette[] = {
    RGB(10, 12, 32),    RGB(20, 24, 52),    RGB(31, 40, 76),
    RGB(55, 72, 120),   RGB(102, 126, 173), RGB(176, 195, 230),
    RGB(204, 247, 239), RGB(255, 246, 216), RGB(255, 225, 118),
    RGB(255, 177, 56),  RGB(249, 111, 53),  RGB(223, 61, 65),
    RGB(114, 36, 65),   RGB(74, 42, 84),    RGB(124, 62, 113),
    RGB(212, 89, 122),  RGB(255, 156, 129), RGB(21, 51, 75),
    RGB(24, 93, 116),   RGB(43, 173, 175),  RGB(112, 240, 202),
    RGB(24, 67, 66),    RGB(47, 125, 93),   RGB(138, 204, 101),
    RGB(132, 78, 57),   RGB(221, 155, 90)
};

#define PAIR(row) row row
#define SIZE16 "\020\020"
/* LIGHT..LAMP: native GraphX RLET. Each row alternates a skip count,
   literal count and literal indices until the width is reached. LIGHT
   and HOME occur only at 2x; PAIR repeats each doubled row in those
   32x32 assets. All other IDs use plain 16x16 sprites for runtime scaling. */
static const char *const pixels[] = {
    [HERO] = SIZE16
        "......AAAA......"
        "....AAIJKKAA...."
        "...AIIOOOOOOA..."
        "...AJOLLLLLMA..."
        "..AJLMAAAAAAMA.."
        "..AOLABBBBBAAA.."
        "..ALLABHBBHABA.."
        "..AMLABIIBIABA.."
        "...AMMAAAAAAM.A."
        "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA"
        "AOLMACTATCAMAIHA"
        "AMA.ADTGTDAA.AJA"
        ".A.ACEFTFECA..A."
        "...AABAAAABA...."
        "....AA...AA.....",
    [LIGHT] = "\040\040"
        PAIR("\016\002JJ\020")
        PAIR("\014\006JJIIJJ\016")
        PAIR("\014\006JJIIJJ\016")
        PAIR("\012\012JJIIHHIIJJ\014")
        PAIR("\010\016JJIIHHHHHHIIJJ\012")
        PAIR("\004\026JJJJIIHHHHHHHHHHIIJJJJ\006")
        PAIR("\002\032JJIIIIHHHHHHHHHHHHHHIIIIJJ\004")
        PAIR("\004\026JJJJIIHHHHHHHHHHIIJJJJ\006")
        PAIR("\010\016JJIIHHHHHHIIJJ\012")
        PAIR("\012\012JJIIHHIIJJ\014")
        PAIR("\014\006JJIIJJ\016")
        PAIR("\014\006JJIIJJ\016")
        PAIR("\016\002JJ\020")
        PAIR("\040")
        PAIR("\016\002II\020")
        PAIR("\040"),
    [STONE] = SIZE16
        "\005\005BBBBB\006"
        "\003\011BBFFEEEBB\004"
        "\002\014BFEEDDEDEEBB\002"
        "\001\016BFEEDDDCDDDEEB\001"
        "\001\016BEEDDDCCDDDDDB\001"
        "\001\016BDDDDDCCDDDDCB\001"
        "\000\017BDDCCCBBBBBCCCB\001"
        "\000\017BCCBBBBBCDDDBBB\001"
        "\000\017BBCDDDEBCDDCCBB\001"
        "\001\017BEEEDDDBBCCBBCB"
        "\001\017BDDDDCCCBCCBCCB"
        "\001\017BDCCCCCCBBBCCCB"
        "\001\016BCCCCBBBCCBCCC\001"
        "\001\016BBBBBCDDCCBBBB\001"
        "\002\013BBBBBCCCBBA\003"
        "\003\011AAAAAAAAA\004",
    [FIR] = SIZE16
        "\007\002AA\007"
        "\006\004AXXA\006"
        "\005\006AUXWWA\005"
        "\005\006AXWVVW\005"
        "\004\010AXWVVVVA\004"
        "\003\012AXWVWVVVVA\003"
        "\002\014AXWWVXVVRVRA\002"
        "\004\010AVXXWVVV\004"
        "\003\012AXXWWVVVVA\003"
        "\002\014AXXWWVVVRVVA\002"
        "\001\016AXWWVVVRRVVVVA\001"
        "\000\020AXWVVVVRRRRVRRRA"
        "\001\016AVVRRARAYARRVA\001"
        "\003\002AA\001\005AAYYA\001\002AA\002"
        "\005\007AAYYYAA\004"
        "\004\011AAAAAAAAA\003",
    [GEM] = SIZE16
        "\006\002AG\010"
        "\005\004AGUT\007"
        "\005\005AGUTA\003\001A\002"
        "\004\007AGUUTSA\001\002AU\002"
        "\002\001A\001\007AGUTTSA\001\003GUA\001"
        "\001\016AGAAGUTTSAGUTA\001"
        "\001\016AGUAUUTTSAGUTA\001"
        "\001\016AGUAAUTTAGUTSA\001"
        "\001\016ATUUAAUTAGUTSA\001"
        "\001\015ATTTUUATGUTSA\002"
        "\002\015ASTTUAGUTSSEA\001"
        "\002\014AESTTAGTSSDA\002"
        "\001\016AEDEASAASDDEEA\001"
        "\001\016ADDCCCCCCCCDDA\001"
        "\002\014ACCCBBBCCCAA\002"
        "\003\011AAAAAAAAA\004",
    [HOME] = "\040\040"
        PAIR("\024\004AAAA\010")
        PAIR("\012\010AAAAAAAA\002\006AAYYAA\006")
        PAIR("\010\022AAQQQQPPPPAAAAYYAA\006")
        PAIR("\006\024AAQQPPPPPPLLLLAAKKAA\006")
        PAIR("\004\026AAQQPPLLLLLLMMLLLLLLAA\006")
        PAIR("\002\032AAQQPPLLLLLLMMLLLLMMLLLLAA\004")
        PAIR("\000\036AAQQPPLLMMLLLLLLMMLLLLMMLLLLAA\002")
        PAIR("\000\040AAPPLLLLLLLLMMLLLLMMLLLLLLMMMMAA")
        PAIR("\002\034AAMMMMMMMMMMMMMMMMMMMMMMMMAA\002")
        PAIR("\002\034AAZZZZZZZZZZZZZZZZZZZZZZYYAA\002")
        PAIR("\002\034AAZZAAJJIIAAAAYYYYAAIIIIYYAA\002")
        PAIR("\002\034AAZZAAIIIIAABBYYYYAAJJIIYYAA\002")
        PAIR("\002\034AAZZAAAAAAAABBYYJJAAAAAAIIAA\002")
        PAIR("\002\034AAZZZZZZZZAAAAYYYYAAZZZZYYAA\002")
        PAIR("\002\034AAYYYYYYYYAABBBBBBAAYYYYYYAA\002")
        PAIR("\002\034AAAAAAAAAAAAAAAAAAAAAAAAAAAA\002"),
    [LAMP] = SIZE16
        "\007\002II\007"
        "\006\004IHHI\006"
        "\005\006JIHGIJ\005"
        "\006\004JOOK\006"
        "\004\010AAALLAAA\004"
        "\004\010AEEEEEEA\004"
        "\004\010AAADDDAA\004"
        "\005\006AEEEDA\005"
        "\005\006AEFDDA\005"
        "\005\006AEFDDA\005"
        "\005\006AEFDDA\005"
        "\005\006AEEDDA\005"
        "\005\006ADDDDA\005"
        "\004\010AFFFFFFA\004"
        "\004\010ADDDDDDA\004"
        "\004\010AAAAAAAA\004",
    [SIGN] = SIZE16
        "................"
        "......AAAA......"
        ".AAAAAAZZAAAAAA."
        ".AHIIIIIIIIIIIA."
        ".AZYYYYYJJJZZYA."
        ".AZZZZZZZZZZZYA."
        ".AZYYYYYYZZZYZA."
        ".AZZZZZZZZZZZYA."
        ".AZYYYZZYYYYZYA."
        ".AYYYYYYYYYYYYA."
        ".AAAAAAZZAAAAAA."
        "......AZYA......"
        "......AZYA......"
        "......AYYA......"
        ".....AAAAAA....."
        "....AAAAAAAA....",
    [MOTH] = SIZE16
        "...A........A..."
        "..AI.A....A.IA.."
        "...A..A..A..A..."
        ".A.AAAAAAAA.A.A."
        "APAAJIJJJJJAAAPA"
        "AQPAIIJJJKKAAPQA"
        "AQOAGAAAAAAGAOOA"
        "AHQAAHABBAHAAQHA"
        ".AIPAHABBAHAPIA."
        "..AAAQGBBGQAAA.."
        ".APQAAGGGGAAQPA."
        ".AHOAJOOOOKAOHA."
        "..APAIIKKIIAPA.."
        "...A.AAAAAA.A..."
        ".....AJA.AJA...."
        "......A...A.....",
    [MAIL] = SIZE16
        "......AAAA......"
        ".....AWXXWA....."
        "...AAUUUUUWAA..."
        "..AWWWWWWWWWVA.."
        "...AAHAAAHAAA..."
        "..AGGAGAAGGGA..."
        "..AGGAGAAAAGA.A."
        ".AGGGGGGGGGGAUUA"
        ".AWUUUUTTTTWASUA"
        ".AWTTTSSSSSASRUA"
        "..ATSAAIIAASRSUA"
        "..ASAHJIIJHASSA."
        "..ASAHHJJHHASA.."
        "..AWAHHHHHHAWA.."
        "...AAAAAAAAAA..."
        "................",
    [WELL] = SIZE16
        ".......G........"
        ".......U........"
        ".....UGGU......."
        "...G..TU..G....."
        "....U.UT.U......"
        "..AAATUUTAAAA..."
        ".AFEEGTUGEEEFA.."
        "AGGUTTTTTTUGGGA."
        "AFTTUUGGUTTTFEA."
        "ADFFEEEEEEFFEDA."
        ".ADDDFFFFDDDEA.."
        ".ACDDEEEEEDDDA.."
        ".ABCDDEEDDCCBA.."
        ".ARRCCCCCCCRRA.."
        "..AAAAAAAAAAA..."
        "................",
    [BOX] = SIZE16
        "................"
        "................"
        "...AAAAAAAAAA..."
        "..AJIIIIIIIIIA.."
        ".AJZZZYYZZZZIJA."
        ".AIYYLLKKLLLYJA."
        ".AJYKLLKLLLMYJA."
        ".AJMMMJJJJMMYJA."
        ".AAAAAIHHIAAAAA."
        ".AJYMAJAAJAMYYA."
        ".AJYLMJJJJMLYJA."
        ".AJYYYYYYYYYYJA."
        ".AJIIIIIIIIIIJA."
        "..AAAAAAAAAAAA.."
        "................"
        "................",
    [CHIME] = SIZE16
        "......AAAA......"
        ".....AJIIJA....."
        "......AJJA......"
        ".....AAAAAA....."
        "....AJIHIJKA...."
        "...AJHIHIJAKA..."
        "...AIHHIJJAKA..."
        "...AIHIJJKAKA..."
        "..AJIIJJJAKKLA.."
        "..AJIJJAAKLLLA.."
        ".AJJJAAAAALLLKA."
        ".AIHHIIIIIIIIJA."
        "..AAAAAAAAAAAA.."
        "......AJJA......"
        ".......AA......."
        "................",
    [CRAB] = SIZE16
        "...A........A..."
        "..AIA......AIA.."
        ".AIKA..AA..AKIA."
        ".AKLA.AJIA.ALKA."
        "..AA.AIIJJA.AA.."
        ".AAAAJIYIYJAAAA."
        "AIJJIAKKKKAIJJIA"
        "AJLKAQAAAAQAKLJA"
        ".ALAQHGAAGHQALA."
        "..AAQHGAAGHQAA.."
        ".AJKAAPPPPAALKA."
        ".ALA.ALKKLA.ALA."
        ".A.AALJLLJLAA.A."
        "..AKAAALLAAAKA.."
        "..A..A....A..A.."
        "................",
    [DEER] = SIZE16
        ".A..A......A..A."
        ".AA.XA....AX.AA."
        "..AX.AA..AA.XA.."
        ".A.AAXAAAAXAA.A."
        "..A.AAJJJJAA.A.."
        ".AXWAXXIIXXAWXA."
        ".AUXWGGXXGGWXUA."
        "..AWAHAAAAHAWA.."
        "...AAHABBAHAA..."
        "....AHABBAHA...."
        "..AAAUUGGUUAAA.."
        ".AWXWAAGGAAWXWA."
        ".A.VAAAJJAAAV.A."
        "..A.AUTJJTUA.A.."
        "....AWA..AWA...."
        "....AA....AA....",
    [SQUID] = SIZE16
        "......AAAA......"
        "....AAFFFFAA...."
        "...AFGFFFFEOA..."
        "..AFGFFEEOOOPA.."
        "..AFGFEFFOOPPA.."
        ".AFFFFEEOOPPOOA."
        ".AFFAAFOOAAOPOA."
        ".AEAGHAOAGHAPOA."
        "..AAGHAOAGHAPA.."
        ".AOAEAAFAAEAOPA."
        "AFOAOPPFFPPOAOFA"
        "AFAOPAAAAAAPOAFA"
        ".AAPAAFOOFAAPAA."
        "..AFA..AA..AFA.."
        ".AFOA......AOFA."
        "..AA........AA..",
    [HERON] = SIZE16
        "..........AAA..."
        "........AAGFFA.."
        ".......AGGAAIEA."
        "......AGEAAAIIIA"
        ".....AGEAA..AAA."
        ".A..AGAA...A..A."
        ".GA.AGA...AG..A."
        ".AGAAGGA.AGA.AG."
        "..AGGFGGAGFAAGA."
        ".AEGFFGFFGEAGEA."
        "AEEFFGHFFEEEFA.."
        ".AAAEFGFFFAAA..."
        "...AEEFFEA......"
        "..AEAAJJA......."
        "..AA.AJ.AJ......"
        "....AA..AA......",
    [DRAGON] = SIZE16
        ".A..A..II..A..A."
        "AIA.JA.IH.AJ.AIA"
        "AJIAGIJIIJIGAIJA"
        ".AJWTUUJJUUTWJA."
        "..AUUTUUUUTTUA.."
        ".AGUAATTTTAAUGA."
        ".ATIHHATTAHHITA."
        ".ATJJIAAAAIJJTA."
        "..ASASAGGASASA.."
        ".ASAGAUUUUAGASA."
        "AUAASAJIIJASAAUA"
        "AUGAUAJHHJAUAGUA"
        ".ATAAAIHHIAAATA."
        "..AAGAIJJIAGAA.."
        "...AUAAJJAAUA..."
        "....AAAAAAAA....",
    [WALK_S] = SIZE16
        "......AAAA......"
        "....AAIJKKAA...."
        "...AIIOOOOOOA..."
        "...AJOLLLLLMA..."
        "..AJLMAAAAAAMA.."
        "..AOLABBBBBAAA.."
        "..ALLABHBBHABA.."
        "..AMLABIIBIABA.."
        "...AMMAAAAAAM.A."
        "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA"
        "AOLMACTATCAMAIHA"
        "AMA.ADTGTDAA.AJA"
        ".A.ACEFTFECA..A."
        ".AABAAAAAAAABA.."
        "..AA.......AA...",
    [HERO_N] = SIZE16
        "......AAAA......"
        "....AAIJKKAA...."
        "...AIIOOOOOOA..."
        "...AJOLLLLLMA..."
        "..AJLMAAAAAAMA.."
        "..AOLAMMMMMAAA.."
        "..ALLAMMMMMABA.."
        "..AMLAMMMMMABA.."
        "...AMMAAAAAAM.A."
        "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA"
        "AOLMACTTTCAMAIHA"
        "AMA.ADDDDDAA.AJA"
        ".A.ACEFTFECA..A."
        "...AABAAAABA...."
        "....AA...AA.....",
    [WALK_N] = SIZE16
        "......AAAA......"
        "....AAIJKKAA...."
        "...AIIOOOOOOA..."
        "...AJOLLLLLMA..."
        "..AJLMAAAAAAMA.."
        "..AOLAMMMMMAAA.."
        "..ALLAMMMMMABA.."
        "..AMLAMMMMMABA.."
        "...AMMAAAAAAM.A."
        "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA"
        "AOLMACTTTCAMAIHA"
        "AMA.ADDDDDAA.AJA"
        ".A.ACEFTFECA..A."
        ".AABAAAAAAAABA.."
        "..AA.......AA...",
    [HERO_W] = SIZE16
        ".....AAAA......."
        "...AAIJKKAA....."
        "..AIIOOOOOOA...."
        "..AJOLLLLLMA...."
        ".AJLMAAAAAAMA..."
        "..AOLABBBMMAAA.."
        "..ALLABHBMMABA.."
        "..AMLABIIMMABA.."
        "...AMMAAAAAAM.A."
        "AJ.ALKKJJIJOOA.."
        "AIAAMMLLOLLLOKA."
        "AHIAMACTATCAMLOA"
        "AJA.AADTGTDA.AMA"
        ".A..ACEFTFECA.A."
        "...AABAAAABA...."
        "....AA...AA.....",
    [WALK_W] = SIZE16
        ".....AAAA......."
        "...AAIJKKAA....."
        "..AIIOOOOOOA...."
        "..AJOLLLLLMA...."
        ".AJLMAAAAAAMA..."
        "..AOLABBBMMAAA.."
        "..ALLABHBMMABA.."
        "..AMLABIIMMABA.."
        "...AMMAAAAAAM.A."
        "AJ.ALKKJJIJOOA.."
        "AIAAMMLLOLLLOKA."
        "AHIAMACTATCAMLOA"
        "AJA.AADTGTDA.AMA"
        ".A..ACEFTFECA.A."
        ".AABAAAAAAAABA.."
        "..AA.......AA...",
    [HERO_E] = SIZE16
        ".......AAAA....."
        ".....AAKKJIAA..."
        "....AOOOOOOIIA.."
        "....AMLLLLLOJA.."
        "...AMAAAAAAMLJA."
        "..AAAMMBBBALOA.."
        "..ABAMMBHBALLA.."
        "..ABAMMIIBALMA.."
        ".A.MAAAAAAMMA..."
        "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA"
        "AOLMACTATCAMAIHA"
        "AMA.ADTGTDAA.AJA"
        ".A.ACEFTFECA..A."
        "...AABAAAABA...."
        "....AA...AA.....",
    [WALK_E] = SIZE16
        ".......AAAA....."
        ".....AAKKJIAA..."
        "....AOOOOOOIIA.."
        "....AMLLLLLOJA.."
        "...AMAAAAAAMLJA."
        "..AAAMMBBBALOA.."
        "..ABAMMBHBALLA.."
        "..ABAMMIIBALMA.."
        ".A.MAAAAAAMMA..."
        "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA"
        "AOLMACTATCAMAIHA"
        "AMA.ADTGTDAA.AJA"
        ".A.ACEFTFECA..A."
        ".AABAAAAAAAABA.."
        "..AA.......AA...",
    /* Phase 12: Morrow, a shore-bird of translucent glass with two
       distinctive crest feathers (mint plumes over an ivory body). */
    [GLASSBIRD] = SIZE16
        "................"
        ".........A...A.."
        "........ATA.ATA."
        "........ATA.ATA."
        "....AAHHHAAAAA.."
        "..JAAHHAHHHAA..."
        ".AJHHHHAHHHHA..."
        "..AHHHHHHHHHHA.."
        ".AHGGGGGGGHHHHA."
        ".AHGGGGGGGHHHHA."
        ".AHGGGGGGGHHHAA."
        "..AHHHHHHHHHAA.."
        "...AAHHHHHHAA..."
        "....Z.....Z....."
        "....Z.....Z....."
        "..ZZZ...ZZZ....."
};

_Static_assert(sizeof pixels / sizeof pixels[0] == ART_COUNT, "Missing art");
_Static_assert(sizeof palette / sizeof palette[0] == SAND - INK + 1, "Missing color");

void art_init(void) {
    gfx_SetPalette(palette, sizeof palette, INK);
    gfx_SetTransparentColor('.');
}

void sprite(uint8_t id, int x, uint8_t y, uint8_t scale) {
    assert(id < ART_COUNT);
    assert(scale && x >= 0 && x + 16 * scale <= GFX_LCD_WIDTH && y + 16 * scale <= GFX_LCD_HEIGHT);
    const void *s = pixels[id];
    if (id >= LIGHT && id <= LAMP) {
        assert(scale == (id == LIGHT || id == HOME ? 2 : 1));
        gfx_RLETSprite_NoClip(s, (unsigned)x, y);
    } else if (scale == 1) gfx_TransparentSprite_NoClip(s, (unsigned)x, y);
    else gfx_ScaledTransparentSprite_NoClip(s, (unsigned)x, y, scale, scale);
}
