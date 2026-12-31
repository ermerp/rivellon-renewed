#include "launcher/texts.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <string_view>

namespace ddmod::launcher {

namespace {

Language g_language = Language::English;

const std::vector<Choice> kOnOff{{"1", {L"On", L"An"}}, {"0", {L"Off", L"Aus"}}};
const std::vector<Choice> kScreen{{"screen", {L"Whole screen", L"Ganzer Bildschirm"}}, {"original", {L"Original", L"Original"}}};
const std::vector<Choice> kFixed{{"1", {L"Repaired", L"Repariert"}}, {"0", {L"Original", L"Original"}}};

}  // namespace

const std::vector<LanguageName>& Languages() {
    static const std::vector<LanguageName> all{{"en", L"English"}, {"de", L"Deutsch"}};
    return all;
}
void SetLanguage(Language language) { g_language = language; }
Language CurrentLanguage() { return g_language; }
const wchar_t* Say(const Words& words) { return g_language == Language::German && words.de ? words.de : words.en; }

std::wstring Say(const Words& words, const std::wstring& one) {
    std::wstring text = Say(words);
    if (const std::size_t at = text.find(L"%1"); at != std::wstring::npos) text.replace(at, 2, one);
    return text;
}

const std::vector<Page>& Pages() {
    static const std::vector<Page> pages{
        {{L"Picture", L"Bild"},
         {{{L"Resolution", L"Auflösung"},
           {L"Automatic takes the size of your screen, up to 1080 lines. More lines show more of the world, with smaller figures.",
            L"Automatisch nimmt die Größe deines Bildschirms, höchstens 1080 Zeilen. Mehr Zeilen zeigen mehr von der Welt, aber kleinere Figuren."},
           {{"Display", "Resolution"}},
           {{"auto", {L"Automatic", L"Automatisch"}}, {"config", {L"As in the game", L"Wie im Spiel"}}, {"1280x720", {L"1280 x 720", L"1280 x 720"}},
            {"1280x800", {L"1280 x 800", L"1280 x 800"}}, {"1920x1080", {L"1920 x 1080", L"1920 x 1080"}},
            {"1920x1200", {L"1920 x 1200", L"1920 x 1200"}}, {"2560x1440", {L"2560 x 1440", L"2560 x 1440"}}}},
          {{L"Full screen", L"Vollbild"},
           {L"Borderless switches to other programs faster. Windows only.", L"Randlos wechselt schneller zu anderen Programmen. Nur unter Windows."},
           {{"DgVoodoo", "FullScreen"}},
           {{"borderless", {L"Borderless", L"Randlos"}}, {"exclusive", {L"Exclusive", L"Exklusiv"}}, {"keep", {L"Leave alone", L"Nicht ändern"}}}},
          {{L"Scaling", L"Skalierung"},
           {L"How a picture smaller than the screen is enlarged. Windows only.", L"Wie ein Bild vergrößert wird, das kleiner als der Bildschirm ist. Nur unter Windows."},
           {{"DgVoodoo", "Scaling"}},
           {{"aspect", {L"Keep proportions", L"Seitenverhältnis"}}, {"stretch", {L"Fill the screen", L"Strecken"}}, {"keep", {L"Leave alone", L"Nicht ändern"}}}},
          {{L"3D shadows", L"3D-Schatten"},
           {L"Shadows that follow the light, repaired for today's graphics cards.", L"Schatten, die dem Licht folgen, repariert für heutige Grafikkarten."},
           {{"Features", "Shadows"}}, kOnOff, Special::None, Pair::Shadows},
          {{L"Fog", L"Nebel"}, {L"The drifting fog of the original, repaired for today's graphics cards.", L"Der ziehende Nebel des Originals, repariert für heutige Grafikkarten."},
           {{"Features", "Fog"}}, kOnOff},
          {{L"Movies fill the screen", L"Filme bildschirmfüllend"},
           {L"The screen can flicker briefly when a movie starts and ends.", L"Beim Start und Ende eines Films kann der Bildschirm kurz flackern."},
           {{"Display", "FullScreenMovies"}}, kOnOff}}},
        {{L"Sight", L"Sicht"},
         {{{L"Hero sees", L"Held sieht"},
           {L"How far persons and monsters are visible.", L"Wie weit Personen und Monster zu sehen sind."}, {{"Sight", "Range"}}, kScreen, Special::None, Pair::Sight},
          {{L"Combat at a distance", L"Kampf auf Entfernung"},
           {L"Bows reach what the hero sees, and enemies notice the hero from farther away in the same proportion.",
            L"Bögen reichen so weit, wie der Held sieht. Gegner bemerken den Helden im gleichen Verhältnis früher."},
           {{"Sight", "Combat"}}, kScreen},
          {{L"Light around the hero", L"Licht um den Helden"},
           {L"The light circle grows with the picture.", L"Der Lichtkreis wächst mit dem Bild."}, {{"Sight", "LightCircle"}}, kScreen, Special::None, Pair::Light},
          {{L"Unexplored areas", L"Unerforschtes Gebiet"},
           {L"How much of the black shroud the hero lifts while walking.", L"Wie viel vom schwarzen Schleier der Held beim Gehen lüftet."}, {{"Sight", "Reveal"}}, kScreen, Special::None, Pair::Shroud},
          {{L"Minimap", L"Minikarte"}, {L"The map marks the persons the hero sees.", L"Die Karte zeigt die Personen, die der Held sieht."}, {{"Sight", "Minimap"}}, kScreen},
          {{L"Double click runs", L"Doppelklick rennt"},
           {L"A double click on the ground makes the hero run there.", L"Nach einem Doppelklick auf den Boden rennt der Held dorthin."}, {{"Movement", "DoubleClickRun"}}, kOnOff}}},
        {{L"Fonts", L"Schrift"},
         {{{L"New letters", L"Neue Buchstaben"},
           {L"Sharp fonts in the style of the original for every text of the game.", L"Scharfe Schriften im Stil des Originals für alle Texte im Spiel."}, {{"Features", "FontHook"}}, kOnOff, Special::None, Pair::Letter},
          {{L"Dialogs", L"Dialoge"}, {L"New letters in conversations.", L"Neue Buchstaben in Gesprächen."}, {{"Family.Dialog", "Enabled"}}, kOnOff, Special::None, Pair::Dialog},
          {{L"Books and letters", L"Bücher und Briefe"}, {L"New letters and more space between the lines.", L"Neue Buchstaben und mehr Abstand zwischen den Zeilen."}, {{"Family.Books", "Enabled"}}, kOnOff, Special::None, Pair::Letter},
          {{L"Windows of the game", L"Fenster im Spiel"}, {L"New letters in the inventory, on signs and in the skill window.", L"Neue Buchstaben im Inventar, auf Schildern und im Fertigkeitenfenster."}, {{"Family.Interface", "Enabled"}}, kOnOff},
          {{L"Main menu and diary", L"Hauptmenü und Tagebuch"}, {L"New letters for the large headings.", L"Neue Buchstaben für die großen Überschriften."}, {{"Family.Menu", "Enabled"}, {"Family.DiaryTitle", "Enabled"}}, kOnOff}}},
        {{L"Repairs", L"Korrekturen"},
         {{{L"Quests and scenes", L"Quests und Szenen"},
           {L"Quests no longer break because of the order in which you do things.", L"Quests brechen nicht mehr ab, nur weil du etwas in anderer Reihenfolge tust."},
           {{"Fixes", "StoryBrokenWheel"}, {"Fixes", "StoryWeather"}, {"Fixes", "StoryTownCrier"}, {"Fixes", "StoryRalphCamera"}, {"Fixes", "StoryMerchantsGuild"},
            {"Fixes", "StoryZombieJake"}, {"Fixes", "StoryJoram"}, {"Fixes", "StoryTipsixKey"}, {"Fixes", "VerdistisPatrol"}, {"Fixes", "StoryElrathKey"},
            {"Fixes", "StoryRobBottle"}, {"Fixes", "StoryVictor"}, {"Fixes", "StoryGarthTrade"}, {"Fixes", "StorySlasher"}, {"Fixes", "StoryCorinnaWine"},
            {"Fixes", "StoryVampire"}, {"Fixes", "StoryMarkham"}, {"Fixes", "StoryBridgeTrolls"}, {"Fixes", "StoryHolyWeapons"}, {"Fixes", "StoryCybuGuards"},
            {"Fixes", "StoryNemrisStatue"}, {"Fixes", "StoryTalkingTree"}, {"Fixes", "StoryBeesGarden"}, {"Fixes", "StoryWineMerchant"}, {"Fixes", "StoryRalphRoom"},
            {"Fixes", "StoryMitoxPoison"}, {"Fixes", "StoryPedroNote"}, {"Fixes", "StorySceneDeaths"}, {"Fixes", "StorySceneTalks"}, {"Fixes", "StoryVarlatRing"},
            {"Fixes", "StoryCellarGuard"}, {"Fixes", "StoryFinnigan"}, {"Fixes", "RegionTimmy"}, {"Fixes", "GardenKey"}},
           kFixed, Special::None, Pair::Quests, Pair::QuestsGerman},
          {{L"Dialogs", L"Dialoge"},
           {L"Answers that led nowhere and rewards that were missing.", L"Antworten, die ins Leere führten, und Belohnungen, die fehlten."},
           {{"Fixes", "DialogMardaneus"}, {"Fixes", "DialogZaknadrix"}, {"Fixes", "DialogTrevor"}, {"Fixes", "DialogMalachias"}, {"Fixes", "DialogJoram"},
            {"Fixes", "DialogHomer"}, {"Fixes", "DialogAlix"}, {"Fixes", "DialogMitox"}, {"Fixes", "DialogRewards"}},
           kFixed, Special::None, Pair::None, Pair::TalksGerman},
          {{L"Skills", L"Fertigkeiten"},
           {L"Skills do what their text says. Some get stronger, thrown spears weaker.", L"Fertigkeiten tun, was ihr Text sagt. Manche werden stärker, geworfene Speere schwächer."},
           {{"Fixes", "ItemSkills"}, {"Fixes", "ItemSkillRemoval"}, {"Fixes", "TrueShot"}, {"Fixes", "CrossbowExpertise"}, {"Fixes", "LightningDamage"},
            {"Fixes", "ShieldExpertise"}, {"Fixes", "SpearThrow"}, {"Fixes", "BanishDamage"}, {"Fixes", "DivineDeathDamage"}, {"Fixes", "EmbraceShadows"},
            {"Fixes", "SummonsInDisguise"}, {"Fixes", "ScorpionTrap"}},
           kFixed},
          {{L"Frost weapons", L"Frostwaffen"},
           {L"Balanced: they freeze by luck, stronger frost more often. Original: every blow freezes everybody.",
            L"Ausgewogen: Sie frieren mit Glück ein, starker Frost öfter. Original: Jeder Schlag friert jeden ein."},
           {{"Fixes", "FrostWeapons"}}, {{"1", {L"Balanced", L"Ausgewogen"}}, {"0", {L"Original", L"Original"}}}},
          {{L"Exploits", L"Schummeleien"},
           {L"Copying items and earning experience without end.", L"Gegenstände verdoppeln und endlos Erfahrung sammeln."},
           {{"Fixes", "SplitNumber"}, {"Fixes", "SplitCancel"}, {"Fixes", "PauseDuplication"}, {"Fixes", "ResurrectedEnemies"}},
           {{"1", {L"Not possible", L"Nicht möglich"}}, {"0", {L"Original", L"Original"}}}}}},
        {{L"Mod", L"Mod"},
         {{{L"Look for updates", L"Nach Updates suchen"},
           {L"This program asks GitHub whether there is a new version.", L"Dieses Programm fragt bei GitHub nach, ob es eine neue Version gibt."}, {{"General", "UpdateCheck"}}, kOnOff},
          {{L"Copy of your saves", L"Spielstände sichern"},
           {L"Copies your saves once for a new version, before the game starts.", L"Kopiert deine Spielstände einmal je neuer Version, bevor das Spiel startet."}, {{"General", "SaveBackup"}}, kOnOff},
          {{L"Banner at the start", L"Hinweis beim Start"},
           {L"Shows at the top left that the mod is running.", L"Zeigt oben links, dass die Mod läuft."}, {{"Overlay", "Status"}},
           {{"banner", {L"Briefly", L"Kurz"}}, {"always", {L"Always", L"Immer"}}, {"off", {L"Off", L"Aus"}}}},
          {{L"Frame rate", L"Bildrate anzeigen"}, {L"Shows the frames per second at the top left.", L"Zeigt oben links die Bilder pro Sekunde."}, {{"Overlay", "ShowFps"}}, kOnOff},
          {{L"All settings", L"Alle Einstellungen"}, {L"The whole list, every single repair included. The explanations are in English.", L"Die ganze Liste, jede einzelne Korrektur inbegriffen. Die Erklärungen sind auf Englisch."}, {}, {}, Special::AllSettings},
          {{L"Game folder", L"Spielordner"}, {L"Choose another installed copy of the game.", L"Eine andere installierte Kopie des Spiels wählen."}, {}, {}, Special::ChooseFolder}}},
    };
    return pages;
}

const std::vector<Words>& Groups() {
    static const std::vector<Words> groups{
        {L"Picture and movies", L"Bild und Filme"},
        {L"Sight, light and distance", L"Sicht, Licht und Entfernung"},
        {L"Mouse, keyboard and walking", L"Maus, Tastatur und Laufen"},
        {L"Fonts", L"Schrift"},
        {L"Repairs: quests and scenes", L"Korrekturen: Quests und Szenen"},
        {L"Repairs: dialogs", L"Korrekturen: Dialoge"},
        {L"Repairs: skills and weapons", L"Korrekturen: Fertigkeiten und Waffen"},
        {L"Repairs: exploits", L"Korrekturen: Schummeleien"},
        {L"Repairs: crashes and windows", L"Korrekturen: Abstürze und Fenster"},
        {L"Banner and frame rate", L"Hinweis und Bildrate"},
        {L"Saves, updates and logs", L"Spielstände, Updates und Protokolle"},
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
        {nullptr, {L"The game", L"Das Spiel"}},
        {L"Larian Studios", {L"Divine Divinity. This mod is not affiliated with or endorsed by Larian Studios.", L"Divine Divinity. Diese Mod steht in keiner Verbindung zu Larian Studios und wird nicht von Larian unterstützt."}},
        {nullptr, {L"What the mod is built on", L"Darauf baut die Mod auf"}},
        {L"ThirteenAG", {L"Ultimate ASI Loader, which loads the mod", L"Ultimate ASI Loader, der die Mod lädt"}},
        {L"Dege", {L"dgVoodoo2, for full screen and scaling on Windows", L"dgVoodoo2, für Vollbild und Skalierung unter Windows"}},
        {L"Tsuda Kageyu", {L"MinHook, with the Hacker Disassembler Engine by Vyacheslav Patkov", L"MinHook, mit der Hacker Disassembler Engine von Vyacheslav Patkov"}},
        {L"Sean Barrett", {L"stb_truetype and stb_image, for letters and pictures", L"stb_truetype und stb_image, für Buchstaben und Bilder"}},
        {nullptr, {L"Fonts and picture", L"Schriften und Bild"}},
        {L"Brian J. Bonislawsky (Astigmatic)", {L"Uncial Antiqua, Fondamento and Marcellus SC", L"Uncial Antiqua, Fondamento und Marcellus SC"}},
        {L"Ana Sanfelippo", {L"Almendra SC", L"Almendra SC"}},
        {L"DejaVu fonts team", {L"DejaVu Sans Condensed", L"DejaVu Sans Condensed"}},
        {L"Ivan Shishkin", {L"The Dark Wood, 1876, the forest behind this menu (recolored)", L"Ein dunkler Wald, 1876, der Wald hinter diesem Menü (umgefärbt)"}},
        {nullptr, {L"Knowledge about the game's insides", L"Wissen über das Innere des Spiels"}},
        {L"vvoland", {L"the notes of OpenDivine, the source of many leads", L"die Notizen von OpenDivine, Quelle vieler Spuren"}},
        {L"atom0s", {L"the developer mode and divproxy", L"der Entwicklermodus und divproxy"}},
        {L"Raanar", {L"Divinity Graphics Extender and Story Editor", L"Divinity Graphics Extender und Story Editor"}},
        {L"usernameak", {L"OsirisRE, notes on the story engine", L"OsirisRE, Notizen zur Story-Engine"}},
        {L"AstroAnchovy", {L"the Korean fan translation, which the mod runs beside", L"die koreanische Fan-Übersetzung, neben der die Mod läuft"}},
        {nullptr, {L"Players who found and explained faults", L"Spieler, die Fehler gefunden und erklärt haben"}},
        {L"Raze", {L"years of answers in the forums, on skills and quests", L"jahrelange Antworten in den Foren, zu Fertigkeiten und Quests"}},
        {L"kiya", {L"the list of quests that break by the order of actions", L"die Liste der Quests, die an der Reihenfolge scheitern"}},
        {L"btnialan", {L"the tombs of the holy weapons, frost weapons", L"die Gräber der heiligen Waffen, Frostwaffen"}},
        {L"lordhoff, EolSunder", {L"the key to Nericon's garden", L"der Schlüssel zu Nericons Garten"}},
        {L"jvb, Hunter, Soccer, Stuff, Before I Play", {L"frost weapons that freeze everybody", L"Frostwaffen, die jeden einfrieren"}},
        {L"Stabbey_the_Clown", {L"the Let's Play that showed the Path of the Divine", L"das Let's Play, das den Pfad des Göttlichen zeigte"}},
        {L"Speed Demos Archive", {L"the steps of the exploits the mod closes", L"die Schritte der Schummeleien, die die Mod verhindert"}},
        {L"Chordian", {L"51 savegames of a whole playthrough, used to test the quest repairs", L"51 Spielstände eines ganzen Durchgangs, mit denen die Quests getestet wurden"}},
        {nullptr, {L"Videos", L"Videos"}},
        {L"Ry.Morrow", {L"impressions, guide and review, which showed problems worth fixing", L"Eindrücke, Anleitung und Test, die lohnende Probleme zeigten"}},
        {L"Magilla Grodd", {L"the history of the patches", L"die Geschichte der Patches"}},
        {nullptr, {L"Archives of patches and texts", L"Archive für Patches und Texte"}},
        {L"RPGWatch, OGDB (Notarzt), Worthplaying, GamesXtreme", {L"Larian's patches and their notes", L"Larians Patches und ihre Beschreibungen"}},
        {L"Redump, Let's Play Archive, Divinity Wiki, DaFont", {L"checksums, playthroughs, names and letters", L"Prüfsummen, Spielberichte, Namen und Buchstaben"}},
        {nullptr, {L"Rivellon Renewed", L"Rivellon Renewed"}},
        {L"ermerp", {L"idea, decisions, design and play tests", L"Idee, Entscheidungen, Gestaltung und Spieltests"}},
        {L"Claude Code (Anthropic)", {L"AI assistant: most of the research, code and automated tests", L"KI-Assistent: der Großteil der Forschung, des Codes und der automatischen Tests"}},
        {nullptr, {L"All sources with links: github.com/ermerp/rivellon-renewed", L"Alle Quellen mit Links: github.com/ermerp/rivellon-renewed"}},
    };
    return credits;
}

}  // namespace ddmod::launcher
