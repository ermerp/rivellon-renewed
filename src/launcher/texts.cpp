#include "launcher/texts.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <string_view>

namespace ddmod::launcher {

namespace {

Language g_language = Language::English;

const std::vector<Choice> kOnOff{{"1", {L"On", L"An", L"Activé"}}, {"0", {L"Off", L"Aus", L"Désactivé"}}};
const std::vector<Choice> kScreen{{"screen", {L"Whole screen", L"Ganzer Bildschirm", L"Écran entier"}}, {"original", {L"Original", L"Original", L"Original"}}};
const std::vector<Choice> kFixed{{"1", {L"Repaired", L"Repariert", L"Corrigé"}}, {"0", {L"Original", L"Original", L"Original"}}};

}  // namespace

const std::vector<LanguageName>& Languages() {
    static const std::vector<LanguageName> all{{"en", 0x09, L"English"}, {"de", 0x07, L"Deutsch"}, {"fr", 0x0C, L"Français"}};
    return all;
}
void SetLanguage(Language language) { g_language = language; }
Language CurrentLanguage() { return g_language; }
const wchar_t* Say(const Words& words) {
    const wchar_t* const own = g_language == Language::German ? words.de : g_language == Language::French ? words.fr : words.en;
    return own ? own : words.en;
}

std::wstring Say(const Words& words, const std::wstring& one) {
    std::wstring text = Say(words);
    if (const std::size_t at = text.find(L"%1"); at != std::wstring::npos) text.replace(at, 2, one);
    return text;
}

const std::vector<Page>& Pages() {
    static const std::vector<Page> pages{
        {{L"Picture", L"Bild", L"Image"},
         {{{L"Resolution", L"Auflösung", L"Résolution"},
           {L"Automatic takes the size of your screen, up to 1080 lines. More lines show more of the world, with smaller figures.",
            L"Automatisch nimmt die Größe deines Bildschirms, höchstens 1080 Zeilen. Mehr Zeilen zeigen mehr von der Welt, aber kleinere Figuren.",
            L"Automatique prend la taille de votre écran, jusqu’à 1080 lignes. Plus de lignes montrent une plus grande partie du monde, avec des personnages plus petits."},
           {{"Display", "Resolution"}},
           {{"auto", {L"Automatic", L"Automatisch", L"Automatique"}}, {"config", {L"As in the game", L"Wie im Spiel", L"Comme dans le jeu"}}, {"1280x720", {L"1280 x 720", L"1280 x 720", L"1280 x 720"}},
            {"1280x800", {L"1280 x 800", L"1280 x 800", L"1280 x 800"}}, {"1920x1080", {L"1920 x 1080", L"1920 x 1080", L"1920 x 1080"}},
            {"1920x1200", {L"1920 x 1200", L"1920 x 1200", L"1920 x 1200"}}, {"2560x1440", {L"2560 x 1440", L"2560 x 1440", L"2560 x 1440"}}}},
          {{L"Full screen", L"Vollbild", L"Plein écran"},
           {L"Borderless switches to other programs faster. Windows only.", L"Randlos wechselt schneller zu anderen Programmen. Nur unter Windows.", L"Sans bordure, on passe plus vite à d’autres programmes. Windows uniquement."},
           {{"DgVoodoo", "FullScreen"}},
           {{"borderless", {L"Borderless", L"Randlos", L"Sans bordure"}}, {"exclusive", {L"Exclusive", L"Exklusiv", L"Exclusif"}}, {"keep", {L"Leave alone", L"Nicht ändern", L"Ne pas modifier"}}}},
          {{L"Scaling", L"Skalierung", L"Mise à l’échelle"},
           {L"How a picture smaller than the screen is enlarged. Windows only.", L"Wie ein Bild vergrößert wird, das kleiner als der Bildschirm ist. Nur unter Windows.", L"Comment agrandir une image plus petite que l’écran. Windows uniquement."},
           {{"DgVoodoo", "Scaling"}},
           {{"aspect", {L"Keep proportions", L"Seitenverhältnis", L"Proportions gardées"}}, {"stretch", {L"Fill the screen", L"Strecken", L"Remplir l’écran"}}, {"keep", {L"Leave alone", L"Nicht ändern", L"Ne pas modifier"}}}},
          {{L"3D shadows", L"3D-Schatten", L"Ombres 3D"},
           {L"Shadows that follow the light, repaired for today's graphics cards.", L"Schatten, die dem Licht folgen, repariert für heutige Grafikkarten.", L"Des ombres qui suivent la lumière, réparées pour les cartes graphiques actuelles."},
           {{"Features", "Shadows"}}, kOnOff, Special::None, Pair::Shadows},
          {{L"Fog", L"Nebel", L"Brouillard"}, {L"The drifting fog of the original, repaired for today's graphics cards.", L"Der ziehende Nebel des Originals, repariert für heutige Grafikkarten.", L"Le brouillard mouvant de l’original, réparé pour les cartes graphiques actuelles."},
           {{"Features", "Fog"}}, kOnOff},
          {{L"Movies fill the screen", L"Filme bildschirmfüllend", L"Vidéos en plein écran"},
           {L"The screen can flicker briefly when a movie starts and ends.", L"Beim Start und Ende eines Films kann der Bildschirm kurz flackern.", L"L’écran peut scintiller brièvement au début et à la fin d’une vidéo."},
           {{"Display", "FullScreenMovies"}}, kOnOff}}},
        {{L"Sight", L"Sicht", L"Vue"},
         {{{L"Hero sees", L"Held sieht", L"Le héros voit"},
           {L"How far persons and monsters are visible.", L"Wie weit Personen und Monster zu sehen sind.", L"Jusqu’où les personnages et les monstres sont visibles."}, {{"Sight", "Range"}}, kScreen, Special::None, Pair::Sight},
          {{L"Combat at a distance", L"Kampf auf Entfernung", L"Combat à distance"},
           {L"Bows reach what the hero sees, and enemies notice the hero from farther away in the same proportion.",
            L"Bögen reichen so weit, wie der Held sieht. Gegner bemerken den Helden im gleichen Verhältnis früher.",
            L"Les arcs portent aussi loin que le héros voit, et les ennemis le remarquent de plus loin dans la même proportion."},
           {{"Sight", "Combat"}}, kScreen},
          {{L"Light around the hero", L"Licht um den Helden", L"Lumière du héros"},
           {L"The light circle grows with the picture.", L"Der Lichtkreis wächst mit dem Bild.", L"Le cercle de lumière grandit avec l’image."}, {{"Sight", "LightCircle"}}, kScreen, Special::None, Pair::Light},
          {{L"Unexplored areas", L"Unerforschtes Gebiet", L"Zones inexplorées"},
           {L"How much of the black shroud the hero lifts while walking.", L"Wie viel vom schwarzen Schleier der Held beim Gehen lüftet.", L"La part du voile noir que le héros lève en marchant."}, {{"Sight", "Reveal"}}, kScreen, Special::None, Pair::Shroud},
          {{L"Minimap", L"Minikarte", L"Mini-carte"}, {L"The map marks the persons the hero sees.", L"Die Karte zeigt die Personen, die der Held sieht.", L"La carte indique les personnages que le héros voit."}, {{"Sight", "Minimap"}}, kScreen},
          {{L"Double click runs", L"Doppelklick rennt", L"Double-clic pour courir"},
           {L"A double click on the ground makes the hero run there.", L"Nach einem Doppelklick auf den Boden rennt der Held dorthin.", L"Un double-clic sur le sol fait courir le héros jusque-là."}, {{"Movement", "DoubleClickRun"}}, kOnOff}}},
        {{L"Fonts", L"Schrift", L"Polices"},
         {{{L"New letters", L"Neue Buchstaben", L"Nouvelles lettres"},
           {L"Sharp fonts in the style of the original for every text of the game.", L"Scharfe Schriften im Stil des Originals für alle Texte im Spiel.", L"Des polices nettes dans le style de l’original pour tous les textes du jeu."}, {{"Features", "FontHook"}}, kOnOff, Special::None, Pair::Letter},
          {{L"Dialogs", L"Dialoge", L"Dialogues"}, {L"New letters in conversations.", L"Neue Buchstaben in Gesprächen.", L"Nouvelles lettres dans les conversations."}, {{"Family.Dialog", "Enabled"}}, kOnOff, Special::None, Pair::Dialog},
          {{L"Books and letters", L"Bücher und Briefe", L"Livres et lettres"}, {L"New letters and more space between the lines.", L"Neue Buchstaben und mehr Abstand zwischen den Zeilen.", L"Nouvelles lettres et plus d’espace entre les lignes."}, {{"Family.Books", "Enabled"}}, kOnOff, Special::None, Pair::Letter},
          {{L"Windows of the game", L"Fenster im Spiel", L"Fenêtres du jeu"}, {L"New letters in the inventory, on signs and in the skill window.", L"Neue Buchstaben im Inventar, auf Schildern und im Fertigkeitenfenster.", L"Nouvelles lettres dans l’inventaire, sur les panneaux et dans la fenêtre des compétences."}, {{"Family.Interface", "Enabled"}}, kOnOff},
          {{L"Main menu and diary", L"Hauptmenü und Tagebuch", L"Menu principal et journal"}, {L"New letters for the large headings.", L"Neue Buchstaben für die großen Überschriften.", L"Nouvelles lettres pour les grands titres."}, {{"Family.Menu", "Enabled"}, {"Family.DiaryTitle", "Enabled"}}, kOnOff}}},
        {{L"Repairs", L"Korrekturen", L"Corrections"},
         {{{L"Quests and scenes", L"Quests und Szenen", L"Quêtes et scènes"},
           {L"Quests no longer break because of the order in which you do things.", L"Quests brechen nicht mehr ab, nur weil du etwas in anderer Reihenfolge tust.", L"Les quêtes ne se bloquent plus à cause de l’ordre de vos actions."},
           {{"Fixes", "StoryBrokenWheel"}, {"Fixes", "StoryWeather"}, {"Fixes", "StoryTownCrier"}, {"Fixes", "StoryRalphCamera"}, {"Fixes", "StoryMerchantsGuild"},
            {"Fixes", "StoryZombieJake"}, {"Fixes", "StoryJoram"}, {"Fixes", "StoryTipsixKey"}, {"Fixes", "VerdistisPatrol"}, {"Fixes", "StoryElrathKey"},
            {"Fixes", "StoryRobBottle"}, {"Fixes", "StoryVictor"}, {"Fixes", "StoryGarthTrade"}, {"Fixes", "StorySlasher"}, {"Fixes", "StoryCorinnaWine"},
            {"Fixes", "StoryVampire"}, {"Fixes", "StoryMarkham"}, {"Fixes", "StoryBridgeTrolls"}, {"Fixes", "StoryHolyWeapons"}, {"Fixes", "StoryCybuGuards"},
            {"Fixes", "StoryNemrisStatue"}, {"Fixes", "StoryTalkingTree"}, {"Fixes", "StoryBeesGarden"}, {"Fixes", "StoryWineMerchant"}, {"Fixes", "StoryRalphRoom"},
            {"Fixes", "StoryMitoxPoison"}, {"Fixes", "StoryPedroNote"}, {"Fixes", "StorySceneDeaths"}, {"Fixes", "StorySceneTalks"}, {"Fixes", "StoryVarlatRing"},
            {"Fixes", "StoryCellarGuard"}, {"Fixes", "StoryFinnigan"}, {"Fixes", "RegionTimmy"}, {"Fixes", "GardenKey"}},
           kFixed, Special::None, Pair::Quests, Pair::QuestsGerman},
          {{L"Dialogs", L"Dialoge", L"Dialogues"},
           {L"Answers that led nowhere and rewards that were missing.", L"Antworten, die ins Leere führten, und Belohnungen, die fehlten.", L"Des réponses qui ne menaient nulle part et des récompenses qui manquaient."},
           {{"Fixes", "DialogMardaneus"}, {"Fixes", "DialogZaknadrix"}, {"Fixes", "DialogTrevor"}, {"Fixes", "DialogMalachias"}, {"Fixes", "DialogJoram"},
            {"Fixes", "DialogHomer"}, {"Fixes", "DialogAlix"}, {"Fixes", "DialogMitox"}, {"Fixes", "DialogRewards"}},
           kFixed, Special::None, Pair::None, Pair::TalksGerman},
          {{L"Skills", L"Fertigkeiten", L"Compétences"},
           {L"Skills do what their text says. Some get stronger, thrown spears weaker.", L"Fertigkeiten tun, was ihr Text sagt. Manche werden stärker, geworfene Speere schwächer.", L"Les compétences font ce que dit leur texte. Certaines deviennent plus fortes, les lances jetées plus faibles."},
           {{"Fixes", "ItemSkills"}, {"Fixes", "ItemSkillRemoval"}, {"Fixes", "TrueShot"}, {"Fixes", "CrossbowExpertise"}, {"Fixes", "LightningDamage"},
            {"Fixes", "ShieldExpertise"}, {"Fixes", "SpearThrow"}, {"Fixes", "BanishDamage"}, {"Fixes", "DivineDeathDamage"}, {"Fixes", "EmbraceShadows"},
            {"Fixes", "SummonsInDisguise"}, {"Fixes", "ScorpionTrap"}},
           kFixed},
          {{L"Frost weapons", L"Frostwaffen", L"Armes de givre"},
           {L"Balanced: they freeze by luck, stronger frost more often. Original: every blow freezes everybody.",
            L"Ausgewogen: Sie frieren mit Glück ein, starker Frost öfter. Original: Jeder Schlag friert jeden ein.",
            L"Équilibré : elles gèlent par chance, un givre plus fort plus souvent. Original : chaque coup gèle tout le monde."},
           {{"Fixes", "FrostWeapons"}}, {{"1", {L"Balanced", L"Ausgewogen", L"Équilibré"}}, {"0", {L"Original", L"Original", L"Original"}}}},
          {{L"Exploits", L"Schummeleien", L"Abus"},
           {L"Copying items and earning experience without end.", L"Gegenstände verdoppeln und endlos Erfahrung sammeln.", L"Copier des objets et gagner de l’expérience sans fin."},
           {{"Fixes", "SplitNumber"}, {"Fixes", "SplitCancel"}, {"Fixes", "PauseDuplication"}, {"Fixes", "ResurrectedEnemies"}},
           {{"1", {L"Not possible", L"Nicht möglich", L"Impossible"}}, {"0", {L"Original", L"Original", L"Original"}}}}}},
        {{L"Mod", L"Mod", L"Mod"},
         {{{L"Look for updates", L"Nach Updates suchen", L"Chercher les mises à jour"},
           {L"This program asks GitHub whether there is a new version.", L"Dieses Programm fragt bei GitHub nach, ob es eine neue Version gibt.", L"Ce programme demande à GitHub s’il existe une nouvelle version."}, {{"General", "UpdateCheck"}}, kOnOff},
          {{L"Copy of your saves", L"Spielstände sichern", L"Copie des sauvegardes"},
           {L"Copies your saves once for a new version, before the game starts.", L"Kopiert deine Spielstände einmal je neuer Version, bevor das Spiel startet.", L"Copie vos sauvegardes une fois par nouvelle version, avant le lancement du jeu."}, {{"General", "SaveBackup"}}, kOnOff},
          {{L"Banner at the start", L"Hinweis beim Start", L"Bandeau au démarrage"},
           {L"Shows at the top left that the mod is running.", L"Zeigt oben links, dass die Mod läuft.", L"Montre en haut à gauche que le mod est actif."}, {{"Overlay", "Status"}},
           {{"banner", {L"Briefly", L"Kurz", L"Brièvement"}}, {"always", {L"Always", L"Immer", L"Toujours"}}, {"off", {L"Off", L"Aus", L"Désactivé"}}}},
          {{L"Frame rate", L"Bildrate anzeigen", L"Images par seconde"}, {L"Shows the frames per second at the top left.", L"Zeigt oben links die Bilder pro Sekunde.", L"Affiche en haut à gauche le nombre d’images par seconde."}, {{"Overlay", "ShowFps"}}, kOnOff},
          {{L"All settings", L"Alle Einstellungen", L"Tous les réglages"}, {L"The whole list, every single repair included. The explanations are in English.", L"Die ganze Liste, jede einzelne Korrektur inbegriffen. Die Erklärungen sind auf Englisch.", L"La liste complète, avec chaque correction. Les explications sont en anglais."}, {}, {}, Special::AllSettings},
          {{L"Game folder", L"Spielordner", L"Dossier du jeu"}, {L"Choose another installed copy of the game.", L"Eine andere installierte Kopie des Spiels wählen.", L"Choisir une autre copie installée du jeu."}, {}, {}, Special::ChooseFolder}}},
    };
    return pages;
}

const std::vector<Words>& Groups() {
    static const std::vector<Words> groups{
        {L"Picture and movies", L"Bild und Filme", L"Image et vidéos"},
        {L"Sight, light and distance", L"Sicht, Licht und Entfernung", L"Vue, lumière et distance"},
        {L"Mouse, keyboard and walking", L"Maus, Tastatur und Laufen", L"Souris, clavier et marche"},
        {L"Fonts", L"Schrift", L"Polices"},
        {L"Repairs: quests and scenes", L"Korrekturen: Quests und Szenen", L"Corrections : quêtes et scènes"},
        {L"Repairs: dialogs", L"Korrekturen: Dialoge", L"Corrections : dialogues"},
        {L"Repairs: skills and weapons", L"Korrekturen: Fertigkeiten und Waffen", L"Corrections : compétences et armes"},
        {L"Repairs: exploits", L"Korrekturen: Schummeleien", L"Corrections : abus"},
        {L"Repairs: crashes and windows", L"Korrekturen: Abstürze und Fenster", L"Corrections : plantages et fenêtres"},
        {L"Banner and frame rate", L"Hinweis und Bildrate", L"Bandeau et images par seconde"},
        {L"Saves, updates and logs", L"Spielstände, Updates und Protokolle", L"Sauvegardes, mises à jour et journaux"},
    };
    return groups;
}

int GroupOf(const std::string& section, const std::string& key) {
    enum { Picture, Sight, Input, Fonts, Quests, Dialogs, Skills, Exploits, Technical, Banner, General };
    const auto is = [&](std::initializer_list<std::string_view> names) { return std::find(names.begin(), names.end(), key) != names.end(); };
    if (section == "Fixes") {
        if (is({"MovieAltTab", "MovieVolume"})) return Picture;
        // The repairs that the short pages switch together stay together here.
        const std::vector<Setting>& together = Pages()[3].settings;
        constexpr int kTarget[] = {Quests, Dialogs, Skills, Skills, Exploits};
        for (std::size_t i = 0; i < std::size(kTarget); ++i) {
            for (const SettingKey& k : together[i].keys) {
                if (key == k.key) return kTarget[i];
            }
        }
        return key.starts_with("Story") ? Quests : key.starts_with("Dialog") ? Dialogs : Technical;
    }
    if (section == "Display" || section == "DgVoodoo" || is({"Fog", "Shadows"})) return Picture;
    if (section == "Sight") return Sight;
    if (section == "Fonts" || section.starts_with("Family.") || is({"FontHook", "TextLanguage"})) return Fonts;
    if (section == "Overlay" || is({"Overlay"})) return Banner;
    if (section == "Input" || section == "Movement" || section == "Keys" || section == "Features") return Input;
    return General;
}

const std::vector<Credit>& Credits() {
    static const std::vector<Credit> credits{
        {nullptr, {L"The game", L"Das Spiel", L"Le jeu"}},
        {L"Larian Studios", {L"Divine Divinity. This mod is not affiliated with or endorsed by Larian Studios.", L"Divine Divinity. Diese Mod steht in keiner Verbindung zu Larian Studios und wird nicht von Larian unterstützt.", L"Divine Divinity. Ce mod n’est ni affilié à Larian Studios ni approuvé par eux."}},
        {nullptr, {L"What the mod is built on", L"Darauf baut die Mod auf", L"Ce sur quoi repose le mod"}},
        {L"ThirteenAG", {L"Ultimate ASI Loader, which loads the mod", L"Ultimate ASI Loader, der die Mod lädt", L"Ultimate ASI Loader, qui charge le mod"}},
        {L"Dege", {L"dgVoodoo2, for full screen and scaling on Windows", L"dgVoodoo2, für Vollbild und Skalierung unter Windows", L"dgVoodoo2, pour le plein écran et la mise à l’échelle sous Windows"}},
        {L"Tsuda Kageyu", {L"MinHook, with the Hacker Disassembler Engine by Vyacheslav Patkov", L"MinHook, mit der Hacker Disassembler Engine von Vyacheslav Patkov", L"MinHook, avec le Hacker Disassembler Engine de Vyacheslav Patkov"}},
        {L"Sean Barrett", {L"stb_truetype and stb_image, for letters and pictures", L"stb_truetype und stb_image, für Buchstaben und Bilder", L"stb_truetype et stb_image, pour les lettres et les images"}},
        {nullptr, {L"Fonts and picture", L"Schriften und Bild", L"Polices et image"}},
        {L"Brian J. Bonislawsky (Astigmatic)", {L"Uncial Antiqua, Fondamento and Marcellus SC", L"Uncial Antiqua, Fondamento und Marcellus SC", L"Uncial Antiqua, Fondamento et Marcellus SC"}},
        {L"Ana Sanfelippo", {L"Almendra SC", L"Almendra SC", L"Almendra SC"}},
        {L"DejaVu fonts team", {L"DejaVu Sans Condensed", L"DejaVu Sans Condensed", L"DejaVu Sans Condensed"}},
        {L"Ivan Shishkin", {L"The Dark Wood, 1876, the forest behind this menu (recolored)", L"Ein dunkler Wald, 1876, der Wald hinter diesem Menü (umgefärbt)", L"La forêt sombre, 1876, la forêt derrière ce menu (recolorée)"}},
        {nullptr, {L"Knowledge about the game's insides", L"Wissen über das Innere des Spiels", L"Connaissances sur l’intérieur du jeu"}},
        {L"vvoland", {L"the notes of OpenDivine, the source of many leads", L"die Notizen von OpenDivine, Quelle vieler Spuren", L"les notes d’OpenDivine, source de nombreuses pistes"}},
        {L"atom0s", {L"the developer mode and divproxy", L"der Entwicklermodus und divproxy", L"le mode développeur et divproxy"}},
        {L"Raanar", {L"Divinity Graphics Extender and Story Editor", L"Divinity Graphics Extender und Story Editor", L"Divinity Graphics Extender et Story Editor"}},
        {L"usernameak", {L"OsirisRE, notes on the story engine", L"OsirisRE, Notizen zur Story-Engine", L"OsirisRE, notes sur le moteur de l’histoire"}},
        {L"AstroAnchovy", {L"the Korean fan translation, which the mod runs beside", L"die koreanische Fan-Übersetzung, neben der die Mod läuft", L"la traduction coréenne des fans, à côté de laquelle le mod fonctionne"}},
        {nullptr, {L"Players who found and explained faults", L"Spieler, die Fehler gefunden und erklärt haben", L"Joueurs qui ont trouvé et expliqué des défauts"}},
        {L"Raze", {L"years of answers in the forums, on skills and quests", L"jahrelange Antworten in den Foren, zu Fertigkeiten und Quests", L"des années de réponses sur les forums, sur les compétences et les quêtes"}},
        {L"kiya", {L"the list of quests that break by the order of actions", L"die Liste der Quests, die an der Reihenfolge scheitern", L"la liste des quêtes qui échouent selon l’ordre des actions"}},
        {L"btnialan", {L"the tombs of the holy weapons, frost weapons", L"die Gräber der heiligen Waffen, Frostwaffen", L"les tombes des armes sacrées, les armes de givre"}},
        {L"lordhoff, EolSunder", {L"the key to Nericon's garden", L"der Schlüssel zu Nericons Garten", L"la clé du jardin de Nericon"}},
        {L"jvb, Hunter, Soccer, Stuff, Before I Play", {L"frost weapons that freeze everybody", L"Frostwaffen, die jeden einfrieren", L"les armes de givre qui gèlent tout le monde"}},
        {L"Stabbey_the_Clown", {L"the Let's Play that showed the Path of the Divine", L"das Let's Play, das den Pfad des Göttlichen zeigte", L"le Let’s Play qui a montré la Voie du Divin"}},
        {L"Speed Demos Archive", {L"the steps of the exploits the mod closes", L"die Schritte der Schummeleien, die die Mod verhindert", L"les étapes des abus que le mod empêche"}},
        {L"Chordian", {L"51 savegames of a whole playthrough, used to test the quest repairs", L"51 Spielstände eines ganzen Durchgangs, mit denen die Quests getestet wurden", L"51 sauvegardes d’une partie complète, utilisées pour tester les corrections de quêtes"}},
        {nullptr, {L"Videos", L"Videos", L"Vidéos"}},
        {L"Ry.Morrow", {L"impressions, guide and review, which showed problems worth fixing", L"Eindrücke, Anleitung und Test, die lohnende Probleme zeigten", L"impressions, guide et critique, qui ont montré des problèmes à corriger"}},
        {L"Magilla Grodd", {L"the history of the patches", L"die Geschichte der Patches", L"l’histoire des correctifs"}},
        {nullptr, {L"Archives of patches and texts", L"Archive für Patches und Texte", L"Archives de correctifs et de textes"}},
        {L"RPGWatch, OGDB (Notarzt), Worthplaying, GamesXtreme", {L"Larian's patches and their notes", L"Larians Patches und ihre Beschreibungen", L"les correctifs de Larian et leurs notes"}},
        {L"Redump, Let's Play Archive, Divinity Wiki, DaFont", {L"checksums, playthroughs, names and letters", L"Prüfsummen, Spielberichte, Namen und Buchstaben", L"sommes de contrôle, récits de parties, noms et lettres"}},
        {nullptr, {L"Rivellon Renewed", L"Rivellon Renewed", L"Rivellon Renewed"}},
        {L"ermerp", {L"idea, decisions, design and play tests", L"Idee, Entscheidungen, Gestaltung und Spieltests", L"idée, décisions, conception et tests en jeu"}},
        {L"Claude Code (Anthropic)", {L"AI assistant: most of the research, code and automated tests", L"KI-Assistent: der Großteil der Forschung, des Codes und der automatischen Tests", L"assistant IA : la plus grande partie de la recherche, du code et des tests automatiques"}},
        {nullptr, {L"All sources with links: github.com/ermerp/rivellon-renewed", L"Alle Quellen mit Links: github.com/ermerp/rivellon-renewed", L"Toutes les sources avec liens : github.com/ermerp/rivellon-renewed"}},
    };
    return credits;
}

}  // namespace ddmod::launcher
