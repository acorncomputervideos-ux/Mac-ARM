/*
 * Ninefold's spelling rules and awkward words (original; docs/SPEECH.md).
 *
 * A rule is "left[letters]right" and the sounds the letters make there.
 * The first that fits wins. In left and right:
 *   #  one or more vowels      ^  one consonant
 *   :  any consonants, or none  +  e, i or y
 *   %  an ending: e, es, ed, er, ing, ely (and the word's end)
 *   _  the word's end or start  &  a voiced consonant
 * other characters stand for themselves.
 */
static const char *const rules[][2] = {
    /* A */
    { "_[a]_", "AX" }, { "_[are]_", "AA R" }, { "_[ar]o", "AX R" }, { "[ar]#", "EH R" }, { "^[as]#", "EY S" },
    { "[a]wa", "AX" }, { "[aw]", "AO" }, { "_:[any]", "EH N IY" }, { "[a]^+#", "EY" }, { "#:[ally]", "AX L IY" },
    { "_[al]#", "AX L" }, { "[again]", "AX G EH N" }, { "#:[ag]e", "IH JH" }, { "[a]^%", "EY" }, { "[a]^+:#", "AE" },
    { "_:[a]^+_", "EY" }, { "_[arr]", "AX R" }, { "[arr]", "AE R" }, { "_:[ar]_", "AA R" }, { "#:[ard]_", "ER D" },
    { "w[ar]", "AO R" }, { "#:[ar]_", "ER" }, { "[ar]", "AA R" }, { "[air]", "EH R" }, { "[ai]", "EY" }, { "[ay]", "EY" }, { "[au]", "AO" },
    { "#:[al]_", "AX L" }, { "#:[als]_", "AX L Z" }, { "[alk]", "AO K" }, { "[al]^", "AO L" }, { "_:[able]", "EY B AX L" },
    { "[able]", "AX B AX L" }, { "[ang]+", "EY N JH" }, { "[a]tion", "EY" }, { "w[a]t", "AA" }, { "qu[a]", "AA" },
    { "w[a]s", "AA" }, { "w[a]n", "AA" }, { "#:^[a]_", "AX" }, { "[a]_", "AA" }, { "_[a]bout", "AX" }, { "_[a]^#", "AX" },
    { "[a]", "AE" },
    /* B */
    { "_[be]^#", "B IH" }, { "[being]", "B IY IH NG" }, { "_[both]_", "B OW TH" }, { "_[bus]#", "B IH Z" },
    { "[buil]", "B IH L" }, { "m[b]_", "" }, { "m[b]s_", "" }, { "[bb]", "B" }, { "[b]", "B" },
    /* C */
    { "_[ch]^", "K" }, { "^e[ch]", "K" }, { "[ch]aos", "K" }, { "[cch]", "CH" }, { "[ch]", "CH" }, { "_s[ci]#", "S AY" },
    { "[ci]a", "SH" }, { "[ci]o", "SH" }, { "[ci]en", "SH" }, { "[cc]+", "K S" }, { "s[c]+", "" }, { "[c]+", "S" }, { "[ck]", "K" }, { "[cc]", "K" },
    { "[com]%", "K AH M" }, { "_[com]", "K AX M" }, { "_[con]", "K AX N" }, { "[c]", "K" },
    /* D */
    { "#:[ded]_", "D IH D" }, { "&e[d]_", "D" }, { "#:^e[d]_", "T" }, { "_[de]^#", "D IH" }, { "_[do]_", "D UW" }, { "_[does]", "D AH Z" },
    { "_[doing]", "D UW IH NG" }, { "_[dow]", "D AW" }, { "[du]a", "JH UW" }, { "[dge]", "JH" }, { "[dg]", "JH" }, { "[dd]", "D" }, { "[d]", "D" },
    /* E */
    { "#:[e]_", "" }, { "_:[e]_", "IY" }, { "#[ed]_", "D" }, { "#:[e]d_", "" }, { "[ev]er", "EH V" }, { "[e]^%", "IY" },
    { "[eri]#", "IH R IY" }, { "[eri]", "EH R IH" }, { "#:[er]#", "ER" }, { "[er]#", "EH R" }, { "[er]", "ER" },
    { "_[even]", "IY V EH N" }, { "#:[e]w", "" }, { "t[ew]", "UW" }, { "s[ew]", "UW" }, { "r[ew]", "UW" }, { "d[ew]", "UW" },
    { "l[ew]", "UW" }, { "z[ew]", "UW" }, { "n[ew]", "UW" }, { "j[ew]", "UW" }, { "ch[ew]", "UW" }, { "[ew]", "Y UW" },
    { "[e]o", "IY" }, { "#:s[es]_", "IH Z" }, { "#:c[es]_", "IH Z" }, { "#:g[es]_", "IH Z" }, { "#:z[es]_", "IH Z" },
    { "#:x[es]_", "IH Z" }, { "#:ch[es]_", "IH Z" }, { "#:sh[es]_", "IH Z" }, { "#:[e]s_", "" }, { "#:[ely]_", "L IY" },
    { "#:[ement]", "M AX N T" }, { "[eful]", "F AX L" }, { "[ee]", "IY" }, { "[earn]", "ER N" }, { "_[ear]^", "ER" }, { "[ead]", "EH D" },
    { "#:[ea]_", "IY AX" }, { "[ea]su", "EH" }, { "[ea]th", "EH" }, { "[ea]", "IY" }, { "[eigh]", "EY" }, { "[ei]", "IY" }, { "_[eye]", "AY" },
    { "[ey]", "IY" }, { "[eu]", "Y UW" }, { "#:[en]_", "AX N" }, { "#:[ent]_", "AX N T" }, { "#:[ence]_", "AX N S" }, { "#:[el]_", "AX L" },
    { "#:[ens]_", "AX N Z" }, { "#:[ents]_", "AX N T S" }, { "#:[els]_", "AX L Z" }, { "#:[et]_", "AX T" }, { "#:[ets]_", "AX T S" },
    { "_[e]x", "IH" }, { "_r[e]^#", "IY" }, { "[e]", "EH" },
    /* F */
    { "[ful]", "F AX L" }, { "[ff]", "F" }, { "[f]", "F" },
    /* G */
    { "[giv]", "G IH V" }, { "_[g]i^", "G" }, { "_[ge]t", "G EH" }, { "su[gges]", "G JH EH S" }, { "[gg]", "G" }, { "_b#[g]", "G" },
    { "[g]+", "JH" }, { "[great]", "G R EY T" }, { "#[gh]", "" }, { "_[gn]", "N" }, { "[gn]_", "N" }, { "[gh]", "G" }, { "[g]", "G" },
    /* H */
    { "_[hav]", "HH AE V" }, { "_[here]", "HH IH R" }, { "_[hour]", "AW ER" }, { "[how]", "HH AW" }, { "[h]#", "HH" }, { "[h]", "" },
    /* I */
    { "_[in]", "IH N" }, { "_[i]_", "AY" }, { "[in]d_", "AY N" }, { "[ier]", "IY ER" }, { "#:r[ied]", "IY D" }, { "[ied]_", "AY D" }, { "[ien]", "IY EH N" },
    { "[ie]t", "AY EH" }, { "_:[i]%", "AY" }, { "[ies]_", "IY Z" }, { "[i]%", "IY" }, { "[ie]", "IY" }, { "[ique]", "IY K" }, { "[i]^+:#", "IH" },
    { "[ir]#", "AY R" }, { "[iz]%", "AY Z" }, { "[is]%", "AY Z" }, { "#:[ice]_", "IH S" }, { "#:[ine]_", "IH N" }, { "#:[ive]_", "IH V" }, { "#:[ite]_", "AY T" }, { "[i]d%", "AY" }, { "+^[i]^+", "IH" }, { "[i]t%", "AY" }, { "#:^[i]^+", "IH" },
    { "[i]^+", "AY" }, { "[ir]", "ER" }, { "[igh]", "AY" }, { "[ild]", "AY L D" }, { "[ign]_", "AY N" }, { "[ign]^", "AY N" }, { "[ign]%", "AY N" },
    { "[i]", "IH" },
    /* J K */
    { "[j]", "JH" }, { "_[k]n", "" }, { "[kk]", "K" }, { "[k]", "K" },
    /* L */
    { "[lo]c#", "L OW" }, { "l[l]", "" }, { "#:^[l]%", "AX L" }, { "[lead]", "L IY D" }, { "[l]", "L" },
    /* M */
    { "[mov]", "M UW V" }, { "[mm]", "M" }, { "[mn]_", "M" }, { "[m]", "M" },
    /* N */
    { "e[ng]+", "N JH" }, { "[ng]r", "NG G" }, { "[ng]#", "NG G" }, { "[ngl]%", "NG G AX L" }, { "[ng]", "NG" }, { "[nk]", "NG K" }, { "[nc]t", "NG K" }, { "[nx]", "NG K S" },
    { "_[now]_", "N AW" }, { "[nn]", "N" }, { "[n]", "N" },
    /* O */
    { "[of]_", "AX V" }, { "[orough]", "ER OW" }, { "#:[or]_", "ER" }, { "#:[ors]_", "ER Z" }, { "[or]", "AO R" }, { "_[one]", "W AH N" }, { "[ow]n_", "OW" }, { "[ow]el", "AW" }, { "[ow]er", "AW" }, { "[ow]d", "AW" }, { "[ow]n", "AW" },
    { "[ow]", "OW" }, { "_[over]", "OW V ER" }, { "[ov]", "AH V" }, { "[o]^%", "OW" }, { "[o]^en", "OW" }, { "[o]^i#", "OW" }, { "[ol]d", "OW L" },
    { "[ought]", "AO T" }, { "[ough]", "AH F" }, { "_[ou]", "AW" }, { "h[ou]s", "AW" }, { "[ous]_", "AX S" }, { "[ously]_", "AX S L IY" }, { "[our]_", "AO R" }, { "[our]", "AO R" },
    { "[ould]", "UH D" }, { "[oup]", "UW P" }, { "[ou]", "AW" }, { "[oy]", "OY" }, { "[oing]", "OW IH NG" }, { "[oi]", "OY" }, { "[oor]", "AO R" },
    { "[ook]", "UH K" }, { "[ood]_", "UH D" }, { "[oo]", "UW" }, { "[o]e", "OW" }, { "[o]_", "OW" }, { "[oa]", "OW" }, { "_[only]", "OW N L IY" },
    { "_[once]", "W AH N S" }, { "c[o]n", "AA" }, { "[o]ng", "AO" }, { "_:^[o]n", "AA" }, { "i[on]", "AX N" }, { "#:[on]_", "AX N" }, { "#:[ons]_", "AX N Z" }, { "#^[on]", "AX N" }, { "#:[om]_", "AX M" },
    { "[o]st_", "OW" }, { "[off]", "AO F" }, { "[other]", "AH DH ER" }, { "[oss]_", "AO S" }, { "[ol]k", "OW" }, { "[ol]l_", "OW L" }, { "#:^[om]", "AH M" }, { "[o]", "AA" },
    /* P */
    { "[ph]", "F" }, { "[peop]", "P IY P" }, { "[pow]", "P AW" }, { "[put]_", "P UH T" }, { "_[pn]", "N" }, { "_[ps]", "S" }, { "[pp]", "P" }, { "[p]", "P" },
    /* Q R */
    { "[quar]", "K W AO R" }, { "[que]_", "K" }, { "[qu]", "K W" }, { "[q]", "K" }, { "_[re]^#", "R IY" }, { "[rr]", "R" }, { "[rh]", "R" }, { "[r]", "R" },
    /* S */
    { "[sch]", "S K" }, { "[sh]", "SH" }, { "#[sion]", "ZH AX N" }, { "[some]", "S AH M" }, { "#[sur]#", "ZH ER" }, { "[sur]#", "SH ER" }, { "#[su]#", "ZH UW" },
    { "#[ssu]#", "SH UW" }, { "#[sed]_", "Z D" }, { "#[s]#", "Z" }, { "[said]", "S EH D" }, { "^[sion]", "SH AX N" }, { "[ssion]", "SH AX N" }, { "[s]s", "" }, { "&[s]_", "Z" },
    { "#:&e[s]_", "Z" }, { "#:^#[s]_", "S" }, { "u[s]_", "S" }, { "i[s]_", "S" }, { "_:#[s]_", "Z" }, { "ew[s]_", "Z" }, { "ow[s]_", "Z" }, { "#[s]m", "Z" }, { "[s]", "S" },
    /* T */
    { "_[the]_", "DH AX" }, { "[to]_", "T UW" }, { "_[than]_", "DH AE N" }, { "_[this]_", "DH IH S" },
    { "_[there]", "DH EH R" }, { "[ther]", "DH ER" }, { "[their]", "DH EH R" }, { "_[them]", "DH EH M" }, { "[these]_", "DH IY Z" }, { "_[then]", "DH EH N" },
    { "[through]", "TH R UW" }, { "[those]", "DH OW Z" }, { "[though]_", "DH OW" }, { "#[th]e", "DH" }, { "[th]ing_", "DH" }, { "[th]", "TH" }, { "#:[ted]_", "T IH D" },
    { "s[ti]#n", "CH" }, { "[ti]o", "SH" }, { "[ti]a", "SH" }, { "[tien]", "SH AX N" }, { "[tur]#", "CH ER" }, { "[ture]", "CH ER" }, { "[tu]a", "CH UW" }, { "[tch]", "CH" },
    { "_[two]", "T UW" }, { "s[t]le", "" }, { "s[t]en_", "" }, { "[tt]", "T" }, { "[t]", "T" },
    /* U */
    { "_[un]i", "Y UW N" }, { "_[un]", "AH N" }, { "_[upon]", "AX P AO N" }, { "t[ur]#", "UH R" }, { "s[ur]#", "UH R" }, { "r[ur]#", "UH R" }, { "d[ur]#", "UH R" },
    { "l[ur]#", "UH R" }, { "[ur]#", "Y UH R" }, { "[ur]", "ER" }, { "[u]^_", "AH" }, { "[u]^^", "AH" }, { "[uy]", "AY" }, { "_g[u]#", "" }, { "g[u]%", "" },
    { "g[u]#", "W" }, { "#n[u]", "Y UW" }, { "t[u]", "UW" }, { "s[u]", "UW" }, { "r[u]", "UW" }, { "d[u]", "UW" }, { "l[u]", "UW" }, { "n[u]", "UW" }, { "j[u]", "UW" }, { "ch[u]", "UW" },
    { "[u]", "Y UW" },
    /* V W X Y Z */
    { "[view]", "V Y UW" }, { "[v]", "V" }, { "_[were]", "W ER" }, { "[wa]s", "W AA" }, { "[where]", "W EH R" }, { "[what]", "W AH T" }, { "[whol]", "HH OW L" }, { "[who]", "HH UW" }, { "[wh]", "W" },
    { "[war]", "W AO R" }, { "[wor]^", "W ER" }, { "[wr]", "R" }, { "[w]", "W" }, { "_[x]", "Z" }, { "[x]", "K S" }, { "[young]", "Y AH NG" }, { "_[you]", "Y UW" }, { "_[yes]", "Y EH S" },
    { "_[y]", "Y" }, { "#:^[y]_", "IY" }, { "#:^[y]i", "IY" }, { "_:[y]_", "AY" }, { "_:[y]#", "AY" }, { "_:[y]^+:#", "IH" }, { "_:[y]^#", "AY" }, { "[y]", "IH" }, { "[zz]", "Z" }, { "[z]", "Z" },
};

/* Words the rules get wrong, and Ninefold's own. ' before the stressed vowel. */
static const char *const words[][2] = {
    { "again", "AX G 'EH N" }, { "against", "AX G 'EH N S T" }, { "alarm", "AX L 'AA R M" }, { "along", "AX L 'AO NG" }, { "also", "'AO L S OW" }, { "always", "'AO L W EY Z" },
    { "am", "AE M" }, { "among", "AX M 'AH NG" }, { "animal", "'AE N AX M AX L" }, { "another", "AX N 'AH DH ER" }, { "answer", "'AE N S ER" }, { "app", "'AE P" }, { "apple", "'AE P AX L" }, { "application", "AE P L IH K 'EY SH AX N" },
    { "applications", "AE P L IH K 'EY SH AX N Z" }, { "are", "AA R" }, { "area", "'EH R IY AX" }, { "aren't", "'AA R N T" }, { "as", "AE Z" }, { "at", "AE T" }, { "away", "AX W 'EY" }, { "be", "B IY" }, { "bear", "B 'EH R" }, { "beautiful", "B Y 'UW T AX F AX L" }, { "because", "B IH K 'AO Z" },
    { "been", "B IH N" }, { "before", "B IH F 'AO R" }, { "bicycle", "B 'AY S IH K AX L" }, { "blood", "B L 'AH D" }, { "body", "B 'AA D IY" }, { "bread", "B R 'EH D" }, { "break", "B R 'EY K" }, { "brother", "B R 'AH DH ER" }, { "build", "B 'IH L D" }, { "busy", "B 'IH Z IY" }, { "button", "B 'AH T AX N" }, { "buy", "B 'AY" },
    { "calendar", "K 'AE L AX N D ER" }, { "came", "K 'EY M" }, { "can", "K AE N" }, { "can't", "K 'AE N T" }, { "chocolate", "CH 'AO K L AX T" }, { "city", "S 'IH T IY" }, { "clothes", "K L 'OW Z" }, { "colour", "K 'AH L ER" }, { "color", "K 'AH L ER" }, { "come", "K 'AH M" }, { "coming", "K 'AH M IH NG" }, { "company", "K 'AH M P AX N IY" }, { "computer", "K AX M P Y 'UW T ER" },
    { "computers", "K AX M P Y 'UW T ER Z" }, { "could", "K UH D" }, { "country", "K 'AH N T R IY" }, { "couldn't", "K 'UH D AX N T" }, { "couple", "K 'AH P AX L" }, { "daughter", "D 'AO T ER" }, { "dead", "D 'EH D" }, { "desktop", "D 'EH S K T AA P" }, { "did", "D IH D" }, { "didn't", "D 'IH D AX N T" }, { "different", "D 'IH F R AX N T" }, { "do", "D UW" }, { "document", "D 'AA K Y AX M AX N T" }, { "does", "D AH Z" }, { "doesn't", "D 'AH Z AX N T" }, { "don't", "D 'OW N T" }, { "done", "D 'AH N" },
    { "door", "D 'AO R" }, { "early", "'ER L IY" }, { "earth", "'ER TH" }, { "eight", "'EY T" }, { "eighteen", "EY T 'IY N" }, { "eighty", "'EY T IY" }, { "eleven", "IH L 'EH V AX N" }, { "empty", "'EH M P T IY" }, { "enough", "IH N 'AH F" }, { "error", "'EH R ER" }, { "even", "'IY V AX N" }, { "evening", "'IY V N IH NG" }, { "every", "'EH V R IY" }, { "everyone", "'EH V R IY W AH N" }, { "everything", "'EH V R IY TH IH NG" }, { "example", "IH G Z 'AE M P AX L" }, { "eye", "'AY" }, { "eyes", "'AY Z" },
    { "family", "F 'AE M L IY" }, { "father", "F 'AA DH ER" }, { "favourite", "F 'EY V R IH T" }, { "feature", "F 'IY CH ER" }, { "february", "F 'EH B R UW EH R IY" }, { "fifteen", "F IH F T 'IY N" }, { "fifty", "F 'IH F T IY" }, { "file", "F 'AY L" }, { "files", "F 'AY L Z" }, { "find", "F 'AY N D" }, { "finder", "F 'AY N D ER" }, { "five", "F 'AY V" }, { "folder", "F 'OW L D ER" }, { "for", "F AO R" }, { "forty", "F 'AO R T IY" }, { "four", "F 'AO R" }, { "friday", "F R 'AY D EY" }, { "friend", "F R 'EH N D" }, { "friends", "F R 'EH N D Z" }, { "from", "F R AH M" }, { "full", "F 'UH L" },
    { "game", "G 'EY M" }, { "girl", "G 'ER L" }, { "give", "G 'IH V" }, { "gone", "G 'AO N" }, { "good", "G 'UH D" }, { "goodbye", "G UH D B 'AY" }, { "great", "G R 'EY T" }, { "group", "G R 'UW P" }, { "had", "HH AE D" }, { "half", "HH 'AE F" }, { "happy", "HH 'AE P IY" }, { "has", "HH AE Z" }, { "have", "HH AE V" }, { "having", "HH 'AE V IH NG" }, { "he", "HH IY" }, { "head", "HH 'EH D" }, { "hear", "HH 'IH R" }, { "heard", "HH 'ER D" }, { "heart", "HH 'AA R T" }, { "heavy", "HH 'EH V IY" }, { "hello", "HH EH L 'OW" }, { "her", "HH ER" }, { "here", "HH 'IH R" }, { "his", "HH IH Z" }, { "honest", "'AA N AX S T" }, { "hour", "'AW ER" }, { "hours", "'AW ER Z" }, { "human", "HH Y 'UW M AX N" }, { "hundred", "HH 'AH N D R AX D" },
    { "i'm", "AY M" }, { "i'll", "AY L" }, { "i've", "AY V" }, { "idea", "AY D 'IY AX" }, { "important", "IH M P 'AO R T AX N T" }, { "information", "IH N F ER M 'EY SH AX N" }, { "internet", "'IH N T ER N EH T" }, { "into", "'IH N T UW" }, { "iron", "'AY ER N" }, { "is", "IH Z" }, { "island", "'AY L AX N D" }, { "isn't", "'IH Z AX N T" }, { "it's", "IH T S" }, { "january", "JH 'AE N Y UW EH R IY" }, { "journey", "JH 'ER N IY" }, { "july", "JH UH L 'AY" }, { "jukebox", "JH 'UW K B AA K S" }, { "laugh", "L 'AE F" }, { "learn", "L 'ER N" }, { "leave", "L 'IY V" }, { "library", "L 'AY B R EH R IY" }, { "listen", "L 'IH S AX N" }, { "little", "L 'IH T AX L" }, { "live", "L 'IH V" }, { "lose", "L 'UW Z" }, { "love", "L 'AH V" },
    { "machine", "M AX SH 'IY N" }, { "many", "M 'EH N IY" }, { "me", "M IY" }, { "memory", "M 'EH M ER IY" }, { "message", "M 'EH S IH JH" }, { "minute", "M 'IH N AX T" }, { "minutes", "M 'IH N AX T S" }, { "money", "M 'AH N IY" }, { "monday", "M 'AH N D EY" }, { "month", "M 'AH N TH" }, { "more", "M 'AO R" }, { "morning", "M 'AO R N IH NG" }, { "most", "M 'OW S T" }, { "mother", "M 'AH DH ER" }, { "mountain", "M 'AW N T AX N" }, { "move", "M 'UW V" }, { "mr", "M 'IH S T ER" }, { "mrs", "M 'IH S IH Z" }, { "ms", "M 'IH Z" }, { "music", "M Y 'UW Z IH K" }, { "mustn't", "M 'AH S AX N T" }, { "my", "M AY" }, { "night", "N 'AY T" }, { "nine", "N 'AY N" }, { "nineteen", "N AY N T 'IY N" }, { "ninety", "N 'AY N T IY" }, { "ninefold", "N 'AY N F OW L D" }, { "none", "N 'AH N" }, { "nothing", "N 'AH TH IH NG" }, { "november", "N OW V 'EH M B ER" },
    { "o'clock", "AX K L 'AA K" }, { "ocean", "'OW SH AX N" }, { "october", "AA K T 'OW B ER" }, { "of", "AH V" }, { "often", "'AO F AX N" }, { "ok", "OW K 'EY" }, { "okay", "OW K 'EY" }, { "on", "AA N" }, { "once", "W 'AH N S" }, { "one", "W 'AH N" }, { "only", "'OW N L IY" }, { "open", "'OW P AX N" }, { "or", "AO R" }, { "orange", "'AO R IH N JH" }, { "other", "'AH DH ER" }, { "our", "AW ER" }, { "people", "P 'IY P AX L" }, { "person", "P 'ER S AX N" }, { "piece", "P 'IY S" }, { "please", "P L 'IY Z" }, { "police", "P AX L 'IY S" }, { "problem", "P R 'AA B L AX M" }, { "program", "P R 'OW G R AE M" }, { "programs", "P R 'OW G R AE M Z" }, { "put", "P 'UH T" }, { "question", "K W 'EH S CH AX N" }, { "quiet", "K W 'AY AX T" }, { "radio", "R 'EY D IY OW" }, { "raspberry", "R 'AE Z B EH R IY" }, { "read", "R 'IY D" }, { "ready", "R 'EH D IY" }, { "really", "R 'IY L IY" }, { "receive", "R IH S 'IY V" }, { "robot", "R 'OW B AA T" },
    { "said", "S EH D" }, { "saturday", "S 'AE T ER D EY" }, { "save", "S 'EY V" }, { "says", "S 'EH Z" }, { "school", "S K 'UW L" }, { "science", "S 'AY AX N S" }, { "second", "S 'EH K AX N D" }, { "seconds", "S 'EH K AX N D Z" }, { "september", "S EH P T 'EH M B ER" }, { "seven", "S 'EH V AX N" }, { "seventeen", "S EH V AX N T 'IY N" }, { "seventy", "S 'EH V AX N T IY" }, { "several", "S 'EH V R AX L" }, { "she", "SH IY" }, { "shoe", "SH 'UW" }, { "should", "SH UH D" }, { "sign", "S 'AY N" }, { "since", "S 'IH N S" }, { "some", "S AH M" }, { "someone", "S 'AH M W AH N" }, { "something", "S 'AH M TH IH NG" }, { "sorry", "S 'AA R IY" }, { "special", "S P 'EH SH AX L" }, { "station", "S T 'EY SH AX N" }, { "sugar", "SH 'UH G ER" }, { "sunday", "S 'AH N D EY" }, { "sure", "SH 'UH R" }, { "sword", "S 'AO R D" }, { "system", "S 'IH S T AX M" },
    { "talk", "T 'AO K" }, { "than", "DH AE N" }, { "that", "DH AE T" }, { "that's", "DH AE T S" }, { "the", "DH AX" }, { "their", "DH EH R" }, { "them", "DH EH M" }, { "then", "DH EH N" }, { "there", "DH EH R" }, { "there's", "DH EH R Z" }, { "they", "DH EY" }, { "they're", "DH EH R" }, { "thing", "TH 'IH NG" }, { "things", "TH 'IH NG Z" }, { "think", "TH 'IH NG K" }, { "thirteen", "TH ER T 'IY N" }, { "thirty", "TH 'ER T IY" }, { "this", "DH IH S" }, { "those", "DH OW Z" }, { "though", "DH OW" }, { "thought", "TH 'AO T" }, { "thousand", "TH 'AW Z AX N D" }, { "three", "TH R 'IY" }, { "through", "TH R 'UW" }, { "thursday", "TH 'ER Z D EY" }, { "time", "T 'AY M" }, { "to", "T UW" }, { "today", "T AX D 'EY" }, { "together", "T AX G 'EH DH ER" }, { "tomorrow", "T AX M 'AA R OW" }, { "tonight", "T AX N 'AY T" }, { "too", "T 'UW" }, { "touch", "T 'AH CH" }, { "trouble", "T R 'AH B AX L" }, { "tuesday", "T 'UW Z D EY" }, { "twelve", "T W 'EH L V" }, { "twenty", "T W 'EH N T IY" }, { "two", "T 'UW" }, { "until", "AH N T 'IH L" }, { "us", "AH S" }, { "use", "Y 'UW Z" }, { "used", "Y 'UW Z D" }, { "using", "Y 'UW Z IH NG" }, { "usual", "Y 'UW ZH UW AX L" }, { "very", "V 'EH R IY" }, { "video", "V 'IH D IY OW" }, { "voice", "V 'OY S" },
    { "walk", "W 'AO K" }, { "want", "W 'AA N T" }, { "wanted", "W 'AA N T IH D" }, { "war", "W 'AO R" }, { "was", "W AH Z" }, { "wasn't", "W 'AH Z AX N T" }, { "water", "W 'AO T ER" }, { "we", "W IY" }, { "wear", "W 'EH R" }, { "weather", "W 'EH DH ER" }, { "wednesday", "W 'EH N Z D EY" }, { "were", "W ER" }, { "what", "W AH T" }, { "what's", "W AH T S" }, { "where", "W 'EH R" }, { "who", "HH UW" }, { "whole", "HH 'OW L" }, { "whose", "HH UW Z" }, { "why", "W 'AY" }, { "window", "W 'IH N D OW" }, { "windows", "W 'IH N D OW Z" }, { "with", "W IH DH" }, { "without", "W IH DH 'AW T" }, { "woman", "W 'UH M AX N" }, { "women", "W 'IH M AX N" }, { "won't", "W 'OW N T" }, { "word", "W 'ER D" }, { "words", "W 'ER D Z" }, { "work", "W 'ER K" }, { "working", "W 'ER K IH NG" }, { "world", "W 'ER L D" }, { "would", "W UH D" }, { "wouldn't", "W 'UH D AX N T" }, { "year", "Y 'IH R" }, { "years", "Y 'IH R Z" }, { "you", "Y UW" }, { "you're", "Y AO R" }, { "young", "Y 'AH NG" }, { "your", "Y AO R" }, { "zero", "Z 'IH R OW" },
    { "procedure", "P R AX S 'IY JH ER" }, { "procedures", "P R AX S 'IY JH ER Z" }, { "algorithm", "'AE L G ER IH DH AX M" },
    { "media", "M 'IY D IY AX" }, { "menu", "M 'EH N Y UW" }, { "menus", "M 'EH N Y UW Z" }, { "appearance", "AX P 'IH R AX N S" },
    { "colours", "K 'AH L ER Z" }, { "colors", "K 'AH L ER Z" }, { "ethernet", "'IY TH ER N EH T" }, { "correct", "K ER 'EH K T" },
    { "correctly", "K ER 'EH K T L IY" }, { "answered", "'AE N S ER D" }, { "alias", "'EY L IY AX S" }, { "aliases", "'EY L IY AX S IH Z" },
    { "behaviour", "B IH HH 'EY V Y ER" }, { "zeros", "Z 'IH R OW Z" }, { "binary", "B 'AY N ER IY" }, { "arrive", "ER 'AY V" },
    { "arrives", "ER 'AY V Z" }, { "calculator", "K 'AE L K Y AX L EY T ER" }, { "original", "ER 'IH JH AX N AX L" },
    { "routine", "R UW T 'IY N" }, { "browser", "B R 'AW Z ER" }, { "dialog", "D 'AY AX L AO G" }, { "copy", "K 'AA P IY" },
    { "copied", "K 'AA P IY D" }, { "value", "V 'AE L Y UW" }, { "values", "V 'AE L Y UW Z" }, { "forward", "F 'AO R W ER D" },
    { "forwards", "F 'AO R W ER D Z" }, { "parrot", "P 'EH R AX T" }, { "solitaire", "S 'AA L AX T EH R" }, { "patience", "P 'EY SH AX N S" },
    { "macintosh", "M 'AE K IH N T AA SH" }, { "stupid", "S T 'UW P IH D" }, { "mouse", "M 'AW S" }, { "house", "HH 'AW S" },
    { "elephant", "'EH L AX F AX N T" }, { "doctor", "D 'AA K T ER" }, { "memory's", "M 'EH M ER IY Z" }, { "minus", "M 'AY N AX S" },
    { "percent", "P ER S 'EH N T" }, { "million", "M 'IH L Y AX N" }, { "billion", "B 'IH L Y AX N" }, { "london", "L 'AH N D AX N" },
    { "december", "D IH S 'EH M B ER" }, { "april", "'EY P R AX L" }, { "august", "'AO G AX S T" }, { "fourteen", "F AO R T 'IY N" },
    { "sixteen", "S IH K S T 'IY N" }, { "sixty", "S 'IH K S T IY" }, { "six", "S 'IH K S" }, { "ten", "T 'EH N" }, { "and", "AE N D" },
    { "but", "B AH T" }, { "it", "IH T" }, { "in", "IH N" },
};
