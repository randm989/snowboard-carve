// Ground that is only partly icy is drawn as sheets of black ice with snow between them: `Glaze` in Look/snow.hlsl. This says which of the
// two a spot is, so that a board throws what it is seen to ride on. The ride itself is evenly slippery there. Keep the two alike.
// Written by BoardSim/tools/make_sheets.py from the red of Look/noise.png.
#pragma once
#include <algorithm>
#include <cmath>

namespace board {

struct Sheets {
    // x, y: metres, as on a course. ice: how icy it is there, 0 to 1.
    static bool at(double x, double y, double ice) {
        if (ice <= 0.06) return false;
        const double t = std::clamp((0.65 * blot(x * 0.075, y * 0.075) + 0.35 * blot(x * 0.16 + 0.4, y * 0.31 + 0.4) - 0.32) / 0.36, 0.0, 1.0);
        return ice - 0.06 - 0.48 * t * t * (3 - 2 * t) > 0;
    }

private:
    static constexpr int side = 64;
    // The picture's red at u, v, which go round after 1.
    static double blot(double u, double v) {
        u = (u - std::floor(u)) * side - 0.5; v = (v - std::floor(v)) * side - 0.5;
        const int i = int(std::floor(u)), k = int(std::floor(v));
        const double a = u - i, b = v - k;
        const auto red = [](int column, int row) { return (rows[row & (side - 1)][column & (side - 1)] - ']') / 33.0; };
        return (red(i, k) * (1 - a) + red(i + 1, k) * a) * (1 - b) + (red(i, k + 1) * (1 - a) + red(i + 1, k + 1) * a) * b;
    }
    static constexpr char rows[side][side + 1] = {
        "txz{xvz}}zvssrtuvxtmhggmrrrrsx|}|ywtqqrrimqqnhgnpsrtsigjioriehjn",
        "wwzzvv{}}ztpjgnrwxuuwrqx{xy{z|}~|wupnnoomtrjighmqvtwwsoorqoicflq",
        "yzyyvwy{zytkhiptwyvw|{{}}||zy{}}yrighlppqtqkhhhnsvtxyxuturohdfhp",
        "x{yvtqtqqpojkntwz|zz}}}~~}|vtwzwog`cilotutqlkffmruwwvttvyurrnffp",
        "uxxxtnlhlmlkpquwz|z{}}~}}}{xuruqhcaekoquurkjjimpuxzuttwyzwrqlefn",
        "qtvvsmhjopjhpruxz{{}~}}|||{ypipnkigntuqrrojimmpsu{xpqwz{{wtqnmfk",
        "ehlqqjfekmkilruxzz{|}}}|{zzwhbjkmijqyuoiihfgnprorzwnnwwyyutvpmhf",
        "bejpnigdihffhorz{yzz{|}|zzxpcadfklklqsldbdhgjnqrtwrinutvvnpurlhd",
        "bgknnmihkeceijmwwuswz|}}{{xocccegilihjcabegcdfjrqllmntuxrkmqokeb",
        "hknqrrphiifhjgfnoqstw{|{ywxrighiefgdeddbdfeccdegfdfgiqxvonnojjhh",
        "inmmqwwpnomhjdcehqsuwzxssuvtngflmkeachkhcbaccdfffabclpuniknlknnj",
        "ehkqvy{wvrtnhbbdfkkswxxuswwvpmhlqoidfnsmc`abbaaba`_`ikngdhifknib",
        "gfkx{||xrpwpgcbccffkuxyywzywsropomkglqvqiba___^^^^^_aaccbdjgijdd",
        "ijqz}}}|wstoecaaaacgqx{|{{|yvpghrsniqwwuqiga`^^^]]]^^^_`cgomknje",
        "pswz|}}|xvtmdcb__`djpx|{yzyvsqhfqvurvwxwtpmjb^^^]]]]^]^`jotsoqni",
        "w{}||}}|xrqjdc`^_cgkqvzxwzxtpqnosutuwwwvrmmia^]]]]]^^]^agntsssts",
        "v{|}|{xuqkjgbba`bkpntvyyy{{yusssspnttvwvspnfa^]]]]]^^]^bimmnrqst",
        "vz{zxvmhhfdge`bimmllnruptyyxwvrqmgmsuwywttqle^]]]]]^^^^bjkhhklrt",
        "sxxwxvngdcfkkefjlifefjjbhrrrvukghhnnrvxwvxwnd^]]]]]^__`clmkiijhk",
        "kovy{yre`binpjmjcdigddb`afiptungghoopvyxvxvod_^]^^^_`_`gtrspmlhf",
        "gmty{ysibcgkpmiheiokhea``bfqrtqjlmqstw{yyyvtkb__`__`aacpvssoonmj",
        "pqtwxwurkhilokfehnighgdbbehnnnpstsvwzz{z|}xqmjabgd`a``dqwsnhijkl",
        "uursuvwvsnommlgdlqooknkijmkjflquwvyz}{{z|}zvupdcfcabaadnusnfa`dm",
        "vxusvxwvrpnkooplszzuplkijnkfddhmrtw{|}|z|}{yuldedcddbfgjlpof_^`l",
        "otutvyvtoppjjotrt{|ztmkhdeehgfdfqstz}}}}}~{togdfebcdgjkggjga^^_i",
        "mrsryxqjfjsmfkqmnx{|yqnjbbeiigeeosrx{||}~}{uhdda`__bhkkhic_^]^^c",
        "jrqqsqjghmtqiilhkrx|ztplebeffbefkmmqrtuz}}|wnga^]]^_bkrjfa_]]]_a",
        "glomgfbemlppkijifgpvyxxtkgfjieeejlmlkknwzz{xria^]]]]^gqjea`^^__a",
        "jfmjcbacgfgfgdee``epuyzwrlgiiiebdnrigkquxxwvunc_^^^]^dkifca^_cgj",
        "idhjigea``baehea^^`flruuqibddeddflqnjhnqruvtrpf`ejd^`gkkmne^_ikm",
        "dbffkkgb__``beb^]^`cfhigjidaacdehlqmkilorvvwvtnlrupejomqvtk`bilj",
        "ihhhiifc`_`bb`_^^_`bddccilgfgga`bltuompmovxxzxspqotrswrsyxujffki",
        "mjhmolfe`_addb`_^_``abghkmihlla_bnwwpgnnnsrsywpkifpwxxuuzzzvqpom",
        "mjglojhg`addeeba`ab`bhonknohfmkeekvwlbbegjimpmjcgghsywuvz{{xsrpo",
        "jnopnikf_`beihhfgeefilrpmlkfaejggirtlb``bhklige`abentxyx{|{ytool",
        "fjopkedb^^_bhlmpnnqqlimkjkhfbadhkkkki`^^_acbca__`cgot{|||}zyulkg",
        "aafjdcdda`adglmompvuoihecffjhcafjpljg_^^^__^__^]^bfnv{}~}|{yuidb",
        "cacgbddjjfefeecgiryvnfb__`dlia^afrtoia__^^]^_^]]^agjoy{}|{zyulef",
        "niecbfgjiea``cceityroga_^`cgc_^_frvrnb__^^^^^^^^_aeikpvzyz{zwspp",
        "uqkfimokc`_^_`bhmquolha^_egfc`^^dorqje_]^^^___^___`deiuwvzz{{xwx",
        "yxxtsvtjd_^^_behmnrmije`cmrkc`^^ahonmlb^]^___`_`a`bdgkssswvyzyzz",
        "|}}{yzvqjba``bgjoqqngijjmttleba`chqnlib_^__``a_adefbjppopquvwy{{",
        "}~~}|{{ztjfcaacotsrnjhjqxzupmgigkilqmecabbbcedcejhkgjqqnrtvzy{||",
        "}~~}||||yqhdcbhpxwsnnkipy{ysoppkjgiliffb``aceikpsspnqokntwuyz{||",
        "}~~}{y|}ztpkicdiuxqjonkowzxupomgdcikhfb_^^_dfilosutusmlrwyxz||||",
        "|}~}yvy|wrrqndbdmuuqspootwspidbc`bilhc`^^]^bedfhnptuuuwz{|||||||",
        "|}}}ysvzuojjfbdgmtwvspqqnppieccb``elfb_^^^^`aabdgcjryzy{{|}}{xxz",
        "{}||wtuyxpggeehkotzzvsspmpmdahhc``ckmi`^^_``bddba`hoy{{|zzzzxtux",
        "yz{{xyzzypkkiinorx|{wusjfnkcdlomfafkoid`_`cbdedbb`eqz}}|yvruuttu",
        "uwxxx|||zrmomouvv{}|vtrgdkihjmjonfhjlkldbcccefddd`bpz}}}|ytsqqnq",
        "ntxvw|}}{rmnpvwyxyzxusrmijlopurssrpnpqplcbcccba`a`bltw{||{wtquoo",
        "lpwuwz|}|yusswxysqtrqpppqmosuxwtvxyyvsmkhfbbaaaadbdlprwz{ytssxso",
        "orvqsyz||zyyzxvslmrnohhlnnpqortux{{{wqlnof`_bcbbeeglprtzywpqsvqr",
        "pwuklty{ywvwxxuoloollgfedjikosux{}}{yxspogabfededgjjntuyztossqop",
        "tyytnstspqoptstrsutmfc`__acgowyz{}|{yzuokigeb``dhjjlqsttvstywron",
        "v{}|xtpicfijppoltxumda_^^_bfnxzzzz{||{qggid__^^gjkjmpoqstqtwyrjo",
        "w}~~|xqedijknmplrtqme_```aejqvyyxx|}|xmdcc`^^]]bedfhjknoqiglnnjo",
        "{~~~}|vhglomlottvnhheaehjgfnqrstux|}|wid`aba_]]_`behgggde`bjqsqu",
        "~~~~}|xosuyxyzxvwjbceglqqkkmmmotwx|}|wqicdfb_^^_bdffdba_`ajtwzz|",
        "~~~~~|xuz|}}~}{wtja_afrxupoqllrwyy}~}wqjhgd_^^^_cdeeb``acjtyz}}~",
        "~~~~}|wwzz|}}}|xrib__`lurnqnefowz|}~}wrmole_^__afcaca`bceox||}~~",
        "~}}|{zxxxx{|{|{ytnh`__elmlnkbfpy{|}}{wuttnhdcedgjeabcaglmrx{{|~~",
        "}||ywvtwyz{zz|{yxunc`aeffgghdirzzyzzwurpoinnilllmlebabknntwwux{}",
        "zzzywvv{|zyyyzywwyrhcceggggegqx{{ywuqtpnjhrxqlopkkijkgfggotnlpsv"
    };
};

}  // namespace board
