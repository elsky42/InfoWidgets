#include <algorithm>
#include <fstream>
#include <iterator>
#include <random>
#include <set>

#include <unistd.h>

#include "ContainerExport.h"
#include "TestSupport.h"

using namespace InfoWidgets;
using namespace InfoWidgets::ContainerExport;
using namespace InfoWidgets::TestSupport;

namespace
{
    ContainerTree::Forest hud()
    {
        ContainerTree::Forest forest{
            make("c1", LayoutMode::Row, {widget("Health"), nested("c2"), widget("Magicka")}),
            make("c2", LayoutMode::Column, {widget("Fire"), nested("c3")}),
            make("c3", LayoutMode::None, {widget("Frost")}),
            make("c4", LayoutMode::Row, {widget("Mass")}),
        };
        forest[0].sizeScale = 0.5f;
        forest[1].sizeScale = 0.4f;
        forest[1].name = "Resists";
        forest[1].gap = 0.03f;
        forest[1].anchorX = LayoutAlign::Center;
        return forest;
    }

    Bundle resists()
    {
        Bundle bundle;
        bundle.containers = pick(hud(), "c2", {{"c2", {100.0f, 200.0f, 50.0f, 80.0f}}}, 1000.0f, 1000.0f);
        bundle.widgets.insert("Fire", toml::table{{"size", 0.25}});
        bundle.widgets.insert("Frost", toml::table{{"size", 0.5}});
        return bundle;
    }

    void testPick()
    {
        std::printf("an export holds the container and everything inside it\n");

        const auto forest = resists().containers;
        check(forest.size() == 2, "nothing else comes along");
        if (forest.size() != 2)
            return;
        check(forest[0].id == "c2" && forest[1].id == "c3", "the container itself is first");
        check(forest[0].name == "Resists", "the name is kept");
        checkNear(forest[0].sizeScale, 0.2f, "the parent's scale is baked in");
        checkNear(forest[0].gap, 0.03f, "the gap is kept");
        checkNear(forest[0].position[0], 0.125f, "drawn position, anchored at the center");
        checkNear(forest[0].position[1], 0.2f, "drawn position, anchored at the top");
        check(widgetsIn(resists()) == std::vector<std::string>{"Fire", "Frost"}, "nested widgets are listed too");
        check(nameOf(resists()) == "Resists" && nameOf({}).empty(), "a bundle is named after its container");
        check(pick(hud(), "missing", {}, 1000.0f, 1000.0f).empty(), "an unknown container gives nothing");
    }

    void testRoundTrip()
    {
        std::printf("a file reads back as it was written\n");

        Bundle bundle = resists();
        bundle.containers[0].name = "Résistances ☀";
        bundle.widgets.insert_or_assign("Fire", toml::table{{"icon", "\uF06D"}});
        const std::string text = format(bundle);
        check(std::all_of(text.begin(), text.end(), [](char c) { return c == '\n' || (c >= ' ' && c < 0x7F); }),
              "it is plain ASCII");
        const auto back = parse(text);
        check(back.has_value(), "it can be read");
        if (!back)
            return;
        check(format(*back) == text, "nothing is lost");
        check(nameOf(*back) == "Résistances ☀", "accents and symbols are kept in names");
        check(back->widgets.at_path("Fire.icon").value_or(std::string{}) == "\uF06D", "icons are kept");
        checkNear(back->widgets.at_path("Frost.size").value_or(0.0f), 0.5f, "widget settings are kept");
    }

    void testRejected()
    {
        std::printf("broken files are rejected as a whole\n");

        const std::string row = "[[containers]]\nid = 'c1'\n";
        check(parse("format = 1\n" + row).has_value(), "an empty container is fine");
        check(!parse(row), "no format");
        check(!parse("format = 2\n" + row), "a newer format");
        check(!parse("format = 1"), "no container");
        check(!parse("format = 1\n" + row + "[[containers]]\nid = 'c2'\n"), "two separate containers");
        check(!parse("format = 1\n" + row + "children = [{kind = 'container', id = 'c9'}]"), "a missing container");
        check(!parse("format = 1\n" + row + "children = [{kind = 'container', id = 'c1'}]"), "a loop");
        check(!parse("format = 1\n" + row + "children = [{kind = 'widget', id = 'Fire'}]"), "no widget settings");
        check(parse("format = 1\n" + row + "children = [{kind = 'widget', id = 'Fire'}]\n[widgets.Fire]").has_value(),
              "empty widget settings are fine");

        const auto swapped = parse("format = 1\n[[containers]]\nid = 'c2'\n" + row +
                                   "children = [{kind = 'container', id = 'c2'}]");
        check(swapped && swapped->containers.front().id == "c1", "the outer container is put first");
    }

    void testGraft()
    {
        std::printf("importing moves widgets and never reuses an id\n");

        auto forest = hud();
        int nextId = 5;
        const std::string root = graft(forest, resists(), {}, nextId);
        check(root == "c5" && nextId == 7, "new ids are handed out");
        check(forest.size() == 6, "existing containers stay, even emptied ones");
        check(ContainerTree::isTopLevel(forest, *ContainerTree::find(forest, root)), "no target means top level");
        check(ContainerTree::find(forest, "c2")->children == std::vector{nested("c3")}, "Fire left its old container");
        check(ContainerTree::find(forest, "c3")->children.empty(), "Frost left its old container");
        check(ContainerTree::find(forest, "c5")->children == std::vector{widget("Fire"), nested("c6")},
              "nested ids follow");
        check(ContainerTree::find(forest, "c6")->children == std::vector{widget("Frost")}, "nested contents follow");
        checkNear(ContainerTree::find(forest, root)->sizeScale, 0.2f, "the size is kept at top level");
        check(!ContainerTree::sanitize(forest), "the result is a valid tree");
    }

    void testGraftIntoTarget()
    {
        std::printf("importing into a container keeps the drawn size\n");

        auto forest = hud();
        int nextId = 5;
        const std::string root = graft(forest, resists(), "c1", nextId);
        const auto &imported = *ContainerTree::find(forest, root);
        check(ContainerTree::find(forest, "c1")->children.back() == nested(root), "it is added last");
        checkNear(ContainerTree::scaleOf(forest, imported), 0.2f, "same size on screen");

        const std::string second = graft(forest, resists(), "c1", nextId);
        check(second != root, "importing twice makes a second container");
        check(!ContainerTree::sanitize(forest), "each widget is still used once");
        check(graft(forest, {}, "c1", nextId).empty(), "an empty bundle does nothing");
    }

    void testFileNames()
    {
        std::printf("container names become safe file names\n");

        check(fileNameFor("Above Health Row") == "Above Health Row", "a plain name is kept");
        check(fileNameFor("HP/MP: \"best\"?") == "HP_MP_ _best__", "forbidden characters");
        check(fileNameFor("../../evil") == "______evil", "no way out of the folder");
        check(fileNameFor("C:\\Windows\\x") == "C__Windows_x", "no absolute path");
        check(fileNameFor("Stats:hidden") == "Stats_hidden", "no alternate data stream");
        check(fileNameFor("Stats.exe") == "Stats_exe", "no second extension");
        check(fileNameFor("  Stats  ") == "Stats", "outer spaces");
        check(fileNameFor("") == "Container" && fileNameFor("   ") == "Container", "nothing usable left");
        check(fileNameFor("con") == "_con" && fileNameFor("Lpt1") == "_Lpt1", "names Windows reserves");
        check(fileNameFor("CON ") == "_CON" && fileNameFor("COM\u00B9") == "_COM\u00B9", "reserved in disguise");
        check(fileNameFor("a\nb\x1b") == "ab", "control characters");
        check(fileNameFor("Stats\u202Elmot") == "Statslmot", "text direction tricks");
        check(fileNameFor("bad\xC3") == "bad" && fileNameFor("\xC0\xAF") == "Container", "invalid UTF-8");
        check(fileNameFor(std::string(500, 'x')).size() == 63, "long names are cut");
        check(fileNameFor(std::string(62, 'x') + "é") == std::string(62, 'x'), "never in the middle of a character");
        check(fileNameFor("Console") == "Console" && fileNameFor("COMA") == "COMA", "names that only start alike");
        check(fileNameFor("Résistances") == "Résistances", "accents are kept");
    }

    void testRandomFileNames()
    {
        std::printf("no name can escape the folder\n");

        const auto base = std::filesystem::temp_directory_path() / ("infowidgets-names-" + std::to_string(getpid()));
        std::filesystem::remove_all(base);
        const auto folder = base / "Exports";

        std::mt19937 random(7);
        const std::string tricky = "./\\:*?\"<>|%$~ \n\r\t\0CONcom1\xC2\xB9\xE2\x80\xAE\xC0\xAF";
        bool safe = true;
        bool stable = true;
        bool saved = true;
        std::set<std::string> written;
        for (int i = 0; i < 5000; ++i)
        {
            std::string name;
            for (std::size_t n = random() % 80; n > 0; --n)
                name += random() % 2 ? tricky[random() % tricky.size()] : static_cast<char>(random() % 256);
            const std::string file = fileNameFor(name);
            safe &= !file.empty() && file.size() <= 64 && file.find_first_of("./\\:*?\"<>|%$~\n") == std::string::npos;
            stable &= fileNameFor(file) == file;
            if (i % 20 == 0)
            {
                saved &= save(folder, name, resists()) && exists(folder, name);
                written.insert(file);
            }
        }
        check(safe, "only safe characters are left");
        check(stable, "a safe name stays as it is");
        check(saved, "saving and looking up clean the name themselves");
        check(std::distance(std::filesystem::directory_iterator(base), {}) == 1, "nothing outside the folder");
        check(list(folder).size() == written.size(), "every file is in the folder");
        std::filesystem::remove_all(base);
    }

    void testHostileContents()
    {
        std::printf("absurd contents are rejected\n");

        const auto file = [](const std::string &container, const std::string &settings) {
            return parse("format = 1\n[[containers]]\nid = 'c1'\n" + container +
                         "\nchildren = [{kind = 'widget', id = 'Fire'}]\n[widgets.Fire]\n" + settings);
        };
        check(file("", "size = 0.02").has_value(), "normal values are fine");
        for (const char *bad : {"nan", "inf", "-inf", "1e30", "-0.1", "1.1"})
            check(!file("", std::string("size = ") + bad), std::string("widget size ") + bad);
        for (const char *bad : {"nan", "inf", "1e30", "0.0", "-1.0"})
            check(!file(std::string("sizeScale = ") + bad, ""), std::string("container scale ") + bad);
        check(!file("sizeScale = 100.0", "size = 0.02"), "a normal size blown up by its container");
        check(!file("gap = 9223372036854775807", ""), "a huge whole number");
        check(!file("position = {x = nan, y = 0.0}", ""), "a position that is no number");
        check(!file("", "color = {r = inf}"), "a value deep inside");
        check(!file("", "icon = '" + std::string(300, 'x') + "'"), "a very long text");

        for (const char *header : {"[=]", "[.a]", " [ .a]", "[[.a]]", "[[ =]]", "[#]", "[", "[[", "[\n]", "[\x01]", "[\u00E9]"})
            check(!parse("format = 1\n[[containers]]\nid = 'c1'\n" + std::string(header)),
                  std::string("a header the parser cannot handle: ") + header);

        for (const char *odd : {"\u00E9", "\u00A9 = 1", "# \u00E9", "\x01", "\x7F", "\xFF"})
            check(!parse("format = 1\n[[containers]]\nid = 'c1'\n" + std::string(odd)), "anything but plain text");

        const auto named = file("name = \"a\\nb\\u202E" + std::string(100, 'x') + "\"", "");
        check(named && nameOf(*named) == "ab" + std::string(61, 'x'), "container names are cleaned and cut");

        std::string growing = "format = 1\n";
        for (int i = 0; i < 20; ++i)
            growing += "[[containers]]\nid = 'c" + std::to_string(i) + "'\nsizeScale = 1000.0\n" +
                       (i < 19 ? "children = [{kind = 'container', id = 'c" + std::to_string(i + 1) + "'}]\n" : "");
        check(!parse(growing), "scales that multiply to infinity, even without widgets");

        const auto nestedFile = [](int count) {
            std::string text = "format = 1\n";
            for (int i = 0; i < count; ++i)
                text += "[[containers]]\nid = 'c" + std::to_string(i) + "'\n" +
                        (i + 1 < count ? "children = [{kind = 'container', id = 'c" + std::to_string(i + 1) + "'}]\n" : "");
            return text;
        };
        check(parse(nestedFile(16)).has_value(), "16 nested containers still work");
        check(!parse(nestedFile(17)), "deeper nesting, which gets slow to lay out");
        check(!parse(nestedFile(201)), "more are rejected");

        auto unusable = resists();
        unusable.widgets.insert_or_assign("Fire", toml::table{{"size", 90.0}});
        check(!save(std::filesystem::temp_directory_path(), "never written", unusable),
              "nothing is exported that could not be imported");
    }

    void testParserErrors()
    {
        std::printf("the parser reports malformed text as an error\n");

        for (const char *text : {"[=]", "[.a]", "a\u00E9 = 1", "[a\u00E9]", "a = 1\u00E9", "a = 1.\u00E9", "\u2028[a] \u00A9"})
        {
            bool rejected = false;
            try
            {
                const auto parsed = toml::parse(std::string_view(text));
            }
            catch (const std::exception &)
            {
                rejected = true;
            }
            check(rejected, text);
        }
        check(toml::parse(std::string_view("a = 'R\u00E9sistances' # \u00E9"))["a"].value_or(std::string{}) ==
                  "R\u00E9sistances",
              "accents in quotes and comments still work");
    }

    void testDamagedFiles()
    {
        std::printf("damaged files never do more than fail\n");

        const std::string original = format(resists());
        std::mt19937 random(11);
        int readable = 0;
        for (int i = 0; i < 20000; ++i)
        {
            std::string text = original;
            for (int n = 1 + random() % 4; n > 0; --n)
            {
                const std::size_t at = random() % text.size();
                switch (random() % 3)
                {
                case 0: text[at] = static_cast<char>(random() % 256); break;
                case 1: text.erase(at, random() % 20); break;
                default: text.insert(at, text.substr(random() % text.size(), random() % 40)); break;
                }
                if (text.empty())
                    text = " ";
            }
            const auto bundle = parse(text);
            if (!bundle)
                continue;
            ++readable;
            auto forest = hud();
            int nextId = 5;
            graft(forest, *bundle, "c1", nextId);
            if (ContainerTree::sanitize(forest))
                check(false, "a damaged file broke the tree");
        }
        check(readable > 100, "some damage is harmless, so importing was tried too");
    }

    void testFiles()
    {
        std::printf("files are saved and listed\n");

        const auto folder = std::filesystem::temp_directory_path() / ("infowidgets-export-" + std::to_string(getpid()));
        std::filesystem::remove_all(folder);

        check(list(folder / "Exports").empty(), "a missing folder is an empty list");
        check(!exists(folder, "Résistances"), "not there yet");
        check(save(folder / "Exports", "Résistances", resists()), "folders are created");
        check(exists(folder / "Exports", "Résistances"), "now it is there");
        check(save(folder / "Exports", "Résistances", resists()), "it can be replaced");
        check(save(folder / "Exports", "alpha", resists()), "a second file");
        std::ofstream(folder / "Exports" / "Broken.toml") << "containers = [";
        std::ofstream(folder / "Exports" / "Huge.toml") << "format = 1\n[[containers]]\nid = 'c1'\n#"
                                                        << std::string(1024 * 1024, 'x');
        std::ofstream(folder / "Exports" / "notes.txt") << "not an export";
        std::filesystem::create_directories(folder / "Exports" / "Folder.toml");

        const auto files = list(folder / "Exports");
        check(files.size() == 4, "only toml files are listed");
        if (files.size() == 4)
        {
            check(files[0].name == "alpha" && files[1].name == "Broken" && files[2].name == "Huge" &&
                      files[3].name == "Résistances",
                  "sorted by name, any case");
            check(files[0].bundle && files[3].bundle, "good files can be imported");
            check(!files[1].bundle, "a broken file is listed without contents");
            check(!files[2].bundle, "so is one that is too big");
        }

        const auto countFiles = [&] {
            return std::distance(std::filesystem::directory_iterator(folder / "Exports"), {});
        };
        const auto before = countFiles();
        check(!save(folder / "Exports", "Folder", resists()), "a file that cannot be moved into place is reported");
        check(countFiles() == before, "and leaves no temporary file behind");

        auto renamed = resists();
        renamed.containers[0].name = "Second";
        const auto alphaName = [&] {
            const auto listed = list(folder / "Exports");
            return listed.empty() || !listed[0].bundle ? std::string{} : nameOf(*listed[0].bundle);
        };
        std::filesystem::create_directories(folder / "Exports" / "alpha.toml.tmp");
        check(!save(folder / "Exports", "alpha", renamed), "a temporary file that cannot be written is reported");
        check(alphaName() == "Resists", "a failed replace keeps the old export");
        std::filesystem::remove(folder / "Exports" / "alpha.toml.tmp");
        check(save(folder / "Exports", "alpha", renamed) && alphaName() == "Second", "a good replace takes its place");
        check(countFiles() == before, "without leaving a temporary file");

        check(!save(folder / "Exports" / "alpha.toml", "x", resists()), "a folder that cannot be made is reported");
        std::filesystem::remove_all(folder);
    }
}

int main()
{
    testPick();
    testRoundTrip();
    testRejected();
    testGraft();
    testGraftIntoTarget();
    testFileNames();
    testRandomFileNames();
    testHostileContents();
    testParserErrors();
    testDamagedFiles();
    testFiles();
    return report();
}
