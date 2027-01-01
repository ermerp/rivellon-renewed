#include "launcher/texts.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <string_view>

#include "core/config.h"

namespace ddmod::launcher {

namespace {

Language g_language = Language::English;

std::vector<setup::SettingText> g_texts;

using Choices = std::vector<setup::SettingText::Choice>;
const Choices kOnOff{{"1", {L"On", L"An", L"Activé"}}, {"0", {L"Off", L"Aus", L"Désactivé"}}};
const Choices kFixed{{"1", {L"Repaired", L"Repariert", L"Corrigé"}}, {"0", {L"Original", L"Original", L"Original"}}};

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

void SetSettingTexts(std::vector<setup::SettingText> texts) { g_texts = std::move(texts); }
const setup::SettingText* TextOf(const std::string& section, const std::string& key) { return setup::FindSettingText(g_texts, section, key); }
const std::wstring& In(const setup::Said& said) { return said[static_cast<std::size_t>(g_language)]; }

std::string Chosen(const setup::SettingText& text, const std::string& value) {
    const auto offers = [&](std::string_view v) {
        return std::find_if(text.choices.begin(), text.choices.end(), [&](const auto& c) { return _stricmp(c.value.c_str(), std::string(v).c_str()) == 0; });
    };
    if (const auto same = offers(value); same != text.choices.end()) return same->value;
    // The words for on and off count where the mod reads a switch, not for a number or an option of dgVoodoo2.
    const bool isSwitch = text.choices.empty() || (offers("0") != text.choices.end() && offers("1") != text.choices.end() && text.section != "DgVoodoo");
    const auto on = isSwitch ? config::ParseBool(value) : std::nullopt;
    return on ? (*on ? "1" : "0") : value;
}

std::vector<setup::SettingText::Choice> ChoicesOf(const setup::SettingText& text, const std::string& section, const std::string& value) {
    if (!text.choices.empty()) return text.choices;
    if (value != "0" && value != "1") return {};
    return section == "Fixes" ? kFixed : kOnOff;
}

bool IsOriginal(const setup::SettingText& text, const std::string& value) {
    for (const auto& c : text.choices) {
        if (c.name[0] == L"Original") return value == c.value;
    }
    return value == "0";
}

const std::vector<Page>& Pages() {
    static const std::vector<Page> pages{
        {{L"Picture", L"Bild", L"Image"},
         {{{{"Display", "Resolution"}}},
          {{{"DgVoodoo", "FullScreen"}}},
          {{{"DgVoodoo", "Scaling"}}},
          {{{"Features", "Shadows"}}, Pair::Shadows},
          {{{"Features", "Fog"}}, Pair::Fog},
          {{{"Display", "FullScreenMovies"}}},
          {{{"Display", "StartupLogo"}}}}},
        {{L"Sight", L"Sicht", L"Vue"},
         {{{{"Sight", "Range"}}, Pair::Sight},
          {{{"Sight", "Combat"}}, Pair::Combat},
          {{{"Sight", "LightCircle"}}, Pair::Light},
          {{{"Sight", "Reveal"}}, Pair::Shroud},
          {{{"Sight", "Minimap"}}, Pair::Map},
          {{{"Movement", "DoubleClickRun"}}}}},
        {{L"Fonts", L"Schrift", L"Polices"},
         {{{{"Features", "FontHook"}}, Pair::Letter},
          {{{"Family.Dialog", "Enabled"}}, Pair::Dialog},
          {{{"Family.Books", "Enabled"}}, Pair::Letter},
          {{{"Family.Interface", "Enabled"}}, Pair::Windows},
          {{{"Family.Menu", "Enabled"}, {"Family.DiaryTitle", "Enabled"}}, Pair::Menu, "Headings"}}},
        {{L"Repairs", L"Korrekturen", L"Corrections"},
         {{{{"Fixes", "StoryBrokenWheel"}, {"Fixes", "StoryWeather"}, {"Fixes", "StoryTownCrier"}, {"Fixes", "StoryRalphCamera"}, {"Fixes", "StoryMerchantsGuild"},
            {"Fixes", "StoryZombieJake"}, {"Fixes", "StoryJoram"}, {"Fixes", "StoryTipsixKey"}, {"Fixes", "VerdistisPatrol"}, {"Fixes", "StoryElrathKey"},
            {"Fixes", "StoryRobBottle"}, {"Fixes", "StoryVictor"}, {"Fixes", "StoryGarthTrade"}, {"Fixes", "StorySlasher"}, {"Fixes", "StoryCorinnaWine"},
            {"Fixes", "StoryVampire"}, {"Fixes", "StoryMarkham"}, {"Fixes", "StoryBridgeTrolls"}, {"Fixes", "StoryHolyWeapons"}, {"Fixes", "StoryCybuGuards"},
            {"Fixes", "StoryNemrisStatue"}, {"Fixes", "StoryTalkingTree"}, {"Fixes", "StoryBeesGarden"}, {"Fixes", "StoryWineMerchant"}, {"Fixes", "StoryRalphRoom"},
            {"Fixes", "StoryMitoxPoison"}, {"Fixes", "StoryPedroNote"}, {"Fixes", "StorySceneDeaths"}, {"Fixes", "StorySceneTalks"}, {"Fixes", "StoryVarlatRing"},
            {"Fixes", "StoryCellarGuard"}, {"Fixes", "StoryFinnigan"}, {"Fixes", "RegionTimmy"}, {"Fixes", "GardenKey"}},
           Pair::Quests, "Quests"},
          {{{"Fixes", "DialogMardaneus"}, {"Fixes", "DialogZaknadrix"}, {"Fixes", "DialogTrevor"}, {"Fixes", "DialogMalachias"}, {"Fixes", "DialogJoram"},
            {"Fixes", "DialogHomer"}, {"Fixes", "DialogAlix"}, {"Fixes", "DialogMitox"}, {"Fixes", "DialogRewards"}},
           Pair::Alix, "Dialogs"},
          {{{"Fixes", "ItemSkills"}, {"Fixes", "ItemSkillRemoval"}, {"Fixes", "TrueShot"}, {"Fixes", "CrossbowExpertise"}, {"Fixes", "LightningDamage"},
            {"Fixes", "ShieldExpertise"}, {"Fixes", "SpearThrow"}, {"Fixes", "BanishDamage"}, {"Fixes", "DivineDeathDamage"}, {"Fixes", "EmbraceShadows"},
            {"Fixes", "SummonsInDisguise"}, {"Fixes", "ScorpionTrap"}},
           Pair::None, "Skills"},
          {{{"Fixes", "FrostWeapons"}}, Pair::Frost},
          {{{"Fixes", "SplitNumber"}, {"Fixes", "SplitCancel"}, {"Fixes", "PauseDuplication"}, {"Fixes", "ResurrectedEnemies"}},
           Pair::None, "Exploits"}}},
        {{L"Mod", L"Mod", L"Mod"},
         {
#if DDMOD_ONLINE
          {{{"General", "UpdateCheck"}}},
#endif
          {{{"General", "SaveBackup"}}},
          {{{"Overlay", "Status"}}},
          {{{"Overlay", "ShowFps"}}},
          {{}, Pair::None, nullptr, Special::AllSettings, {L"All settings", L"Alle Einstellungen", L"Tous les réglages"},
           {L"The whole list, with every single repair, each explained.", L"Die ganze Liste mit jeder einzelnen Korrektur, jede erklärt.", L"La liste complète avec chaque correction, chacune expliquée."}},
          {{}, Pair::None, nullptr, Special::ChooseFolder, {L"Game folder", L"Spielordner", L"Dossier du jeu"},
           {L"Choose another installed copy of the game.", L"Eine andere installierte Kopie des Spiels wählen.", L"Choisir une autre copie installée du jeu."}}}},
    };
    return pages;
}

Pair PairOf(const std::string& section, const std::string& key) {
    if (key == "StoryHolyWeapons") return Pair::Quests;
    if (key == "DialogAlix") return Pair::Alix;
    if (key == "InsideFloor") return Pair::Floor;
    if (section == "Family.Menu" && key == "Enabled") return Pair::Menu;
    for (const Page& page : Pages()) {
        for (const Setting& s : page.settings) {
            if (s.keys.size() == 1 && section == s.keys[0].section && key == s.keys[0].key) return s.pair;
        }
    }
    return Pair::None;
}

int GroupOf(const std::string& section, const std::string& key) {
    enum { Picture, Sight, Input, Fonts, Quests, Dialogs, Skills, Exploits, Technical, Banner, General };
    const auto is = [&](std::initializer_list<std::string_view> names) { return std::find(names.begin(), names.end(), key) != names.end(); };
    if (section == "Fixes") {
        if (is({"MovieAltTab", "AltTabFlash", "NotResponding", "MovieVolume"})) return Picture;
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
        {L"Raze", {L"years of answers in the forums, on skills and quests", L"jahrelange Antworten in den Foren, zu Fähigkeiten und Aufträgen", L"des années de réponses sur les forums, sur les capacités et les quêtes"}},
        {L"kiya", {L"the list of quests that break by the order of actions", L"die Liste der Aufträge, die an der Reihenfolge scheitern", L"la liste des quêtes qui échouent selon l’ordre des actions"}},
        {L"btnialan", {L"the tombs of the holy weapons, frost weapons", L"die Gräber der heiligen Waffen, Frostwaffen", L"les tombes des armes sacrées, les armes de gel"}},
        {L"lordhoff, EolSunder", {L"the key to Nericon's garden", L"der Schlüssel zu Nerikons Garten", L"la clé du jardin de Néricon"}},
        {L"jvb, Hunter, Soccer, Stuff, Before I Play", {L"frost weapons that freeze everybody", L"Frostwaffen, die jeden einfrieren", L"les armes de gel qui gèlent tout le monde"}},
        {L"Stabbey_the_Clown", {L"the Let's Play that showed the Path of the Divine", L"das Let's Play, das den Pfad des Göttlichen zeigte", L"le Let’s Play qui a montré le Chemin de l’Élu"}},
        {L"Speed Demos Archive", {L"the steps of the exploits the mod closes", L"die Schritte der Schummeleien, die die Mod verhindert", L"les étapes des abus que le mod empêche"}},
        {L"Chordian", {L"51 savegames of a whole playthrough, used to test the quest repairs", L"51 Spielstände eines ganzen Durchgangs, mit denen die Korrekturen der Aufträge getestet wurden", L"51 sauvegardes d’une partie complète, utilisées pour tester les corrections de quêtes"}},
        {nullptr, {L"Videos", L"Videos", L"Vidéos"}},
        {L"Ry.Morrow", {L"impressions, guide and review, which showed problems worth fixing", L"Eindrücke, Anleitung und Test, die zeigten, was sich zu verbessern lohnt", L"impressions, guide et critique, qui ont montré des problèmes à corriger"}},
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
