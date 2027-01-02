#include "../FlashCore/Swf.hpp"
#include "../FlashCore/FlaExport.hpp"
#include "../FlashCore/Abc.hpp"
#include "../FlashCore/Search.hpp"
#include "../FlashCore/Symbols.hpp"
#include "../FlashCore/ClassEditing.hpp"
#include "../FlashCore/Avm2Code.hpp"

#include <Windows.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <iostream>
#include <map>
#include <sstream>

namespace
{
std::string utf8(std::wstring_view value)
{
    if (value.empty())
        return {};
    const auto length = static_cast<int>(value.size());
    const auto bytes = WideCharToMultiByte(CP_UTF8, 0, value.data(), length, nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.data(), length, result.data(), bytes, nullptr, nullptr);
    return result;
}

std::size_t index_of(std::wstring_view text)
{
    std::string narrow;
    for (const auto digit : text)
    {
        if (digit < L'0' || digit > L'9')
            throw std::runtime_error("Indice de tag invalide.");
        narrow += static_cast<char>(digit);
    }
    std::size_t value{};
    const auto end = narrow.data() + narrow.size();
    const auto result = std::from_chars(narrow.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::runtime_error("Indice de tag invalide.");
    return value;
}

double scale_of(std::wstring_view text)
{
    std::string narrow;
    for (const auto character : text)
    {
        if (character > 127)
            throw std::runtime_error("Échelle d’image invalide.");
        narrow += static_cast<char>(character);
    }
    double scale{};
    const auto end = narrow.data() + narrow.size();
    const auto result = std::from_chars(narrow.data(), end, scale);
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::runtime_error("Échelle d’image invalide.");
    return scale;
}

struct WebCommandOptions
{
    std::filesystem::path context;
    flash::WebBackend backend = flash::WebBackend::javascript;
};

WebCommandOptions web_options(int argc, wchar_t** argv)
{
    WebCommandOptions options;
    if (argc > 4)
    {
        const std::wstring_view last(argv[argc - 1]);
        if (last == L"--wasm" || last == L"--js")
        {
            if (last == L"--wasm") options.backend = flash::WebBackend::webassembly;
            --argc;
        }
    }
    if (argc > 5 || (argc == 5 && std::wstring_view(argv[4]).starts_with(L"--")))
        throw std::runtime_error("Choisissez --js ou --wasm après le chemin d’export.");
    if (argc == 5) options.context = argv[4];
    return options;
}

// An explicit declaration is scoped to this invocation. Never interpret piped data
// as consent, and keep prompts off stdout (JSON, lists and script output).
bool confirm_ownership(std::wstring_view command, const wchar_t* source)
{
    DWORD mode{};
    if (!GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) ||
        !GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode)) return false;
    std::cerr << utf8(source) << '\n'
              << (command == L"export-html5-workspace" ?
                    "Êtes-vous propriétaire des SWF du dossier ? / Do you own the SWFs in this folder?" :
                    "Êtes-vous propriétaire de ce fichier ? / Do you own this file?")
              << " [oui/yes, non/no] (non/no) ";
    std::string answer;
    if (!std::getline(std::cin, answer)) return false;
    std::ranges::transform(answer, answer.begin(), [](char c)
    {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c;
    });
    return answer == "o" || answer == "oui" || answer == "y" || answer == "yes";
}

bool read_only_command(std::wstring_view command, int argc, wchar_t** argv)
{
    // New commands require ownership until deliberately classified as read-only.
    static constexpr std::wstring_view inspection[]{
        L"info", L"list", L"search", L"references", L"inspect", L"disasm", L"decompile", L"binary-preview",
        L"abc-opcodes", L"abc-list", L"abc-classes", L"abc-class", L"abc-audit", L"abc-coverage",
        L"abc-source", L"abc-pcode", L"abc-simplify", L"abc-graph", L"obfuscation-info",
        L"export-project", L"export-visuals"
    };
    if (std::ranges::find(inspection, command) != std::end(inspection)) return true;

    if (command == L"export-all" && argc == 4)
        return !std::filesystem::exists(argv[3]) || (std::filesystem::is_directory(argv[3]) &&
            std::filesystem::is_empty(argv[3]));
    int output = 0;
    if (command == L"export-xml") output = 3;
    if (command == L"export" || command == L"raw" || command == L"image" || command == L"text-svg" ||
        command == L"font-preview" || command == L"frame" || command == L"sprite-animation") output = 4;
    if (command == L"sprite-frame") output = 5;
    if (!output || argc <= output) return false;
    // Refuse existing files, including hard links or aliases to the input SWF.
    return !std::filesystem::exists(argv[output]);
}

void usage()
{
    std::cout << R"(FlashTool — inspection de fichiers SWF

  FlashTool [--owner | --read-only] <commande> ...
  --owner      Je confirme être propriétaire du fichier ou des SWF du dossier.
               I confirm that I own the file or all SWFs in the folder.
  --read-only  Lecture seule / Read-only. Pas de modification ni d’export HTML5.
  Sans console, lecture seule par défaut / Non-interactive default is read-only.

  FlashTool info <film.swf>
  FlashTool list <film.swf>
  FlashTool references <film.swf> <classe.qualifiée> <ligne> <colonne>
  FlashTool rename-symbol <film.swf> <classe.qualifiée> <ligne> <colonne> <nom> <copie.swf>
  FlashTool search <film.swf> <motif> [--source|--references|--pcode|--text|--constants|--tags] [--regex] [--case]
  FlashTool inspect <film.swf> <index>
  FlashTool disasm <film.swf> <index>
  FlashTool decompile <film.swf> <index>
  FlashTool export <film.swf> <index> <destination>
  FlashTool raw <film.swf> <index> <destination>
  FlashTool unpack <film.swf> <destination.swf>
  FlashTool compress <film.swf> <destination.swf>
  FlashTool export-xml <film.swf> <destination.xml>
  FlashTool import-xml <film.xml> <destination.swf>
  FlashTool frame <film.swf> <image> <destination.svg|.png|.bmp|.jpg|.tiff>
  FlashTool sprite-frame <film.swf> <index> <image> <destination.svg|.png|.bmp|.jpg|.tiff>
  FlashTool sprite-animation <film.swf> <index> <destination.gif|.apng|.svg> [échelle]
  FlashTool class-edit <film.swf> <tag-abc> <classe> <source.as> <copie.swf> <asc.jar>
  FlashTool class-new <film.swf> <classe> <source.as> <copie.swf> <asc.jar>
  FlashTool export-all <film.swf> <dossier>
  FlashTool --owner export-fla <film.swf> <dossier vide>
  FlashTool export-project <film.swf> <dossier vide>
  FlashTool export-html5 <film.swf> <dossier vide> [espace de travail] [--js|--wasm]
  FlashTool export-html5-classes <film.swf> <classes.js>
  FlashTool export-html5-workspace <dossier source> <dossier vide> [film principal] [--js|--wasm]
  FlashTool abc-list <film.swf> <tag>
  FlashTool abc-classes <film.swf> <tag>
  FlashTool as3-api <playerglobal.swc|builtin.abc> [--constants|--event-signatures]
  FlashTool abc-opcodes <film.swf>
  FlashTool abc-class <film.swf> <tag> <classe>
  FlashTool abc-audit <film.swf> <tag>
  FlashTool abc-coverage <film.swf> <tag>
  FlashTool obfuscation-info <film.swf>
  FlashTool deobfuscate <film.swf> <copie.swf> [tag [classe]] [--names] [--strings]
  FlashTool abc-source <film.swf> <tag> <méthode>
  FlashTool abc-pcode <film.swf> <tag> <méthode>
  FlashTool abc-simplify <film.swf> <tag> <méthode>
  FlashTool abc-graph <film.swf> <tag> <méthode>
  FlashTool abc-edit <film.swf> <tag> <méthode> <instructions.txt> <destination.swf>
  FlashTool abc-replace <film.swf> <tag> <bloc.abc> <destination.swf>
  FlashTool abc-string <film.swf> <tag> <constante> <texte.txt> <destination.swf>
  FlashTool image <film.swf> <tag> <destination.svg|.png|.bmp|.jpg|.tiff> [échelle matricielle]
  FlashTool export-visuals <film.swf> <dossier vide> <.svg|.png|.bmp|.jpg|.tiff>
  FlashTool text-svg <film.swf> <tag> <destination.svg>
  FlashTool replace-tag <film.swf> <index> <contenu.bin> <destination.swf>
  FlashTool replace-binary <film.swf> <index> <contenu.bin> <destination.swf>
  FlashTool replace-text <film.swf> <index> <texte.txt> <destination.swf>
  FlashTool replace-image <film.swf> <index> <image> <destination.swf>
  FlashTool replace-sound <film.swf> <index> <audio> <destination.swf>
  FlashTool font-preview <film.swf> <index> <destination.svg>
  FlashTool binary-preview <film.swf> <index>

Les indices commencent à 0. La commande export écrit le format natif ou converti du tag.
)";
}
}

int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8);
    const std::wstring_view access_flag = argc > 1 ? argv[1] : L"";
    const bool owner = access_flag == L"--owner";
    const bool read_only = access_flag == L"--read-only";
    if (owner || read_only)
    {
        --argc;
        ++argv;
        if (argc > 1 && (std::wstring_view(argv[1]) == L"--owner" || std::wstring_view(argv[1]) == L"--read-only"))
            return 2;
    }
    if (argc == 1 || std::wstring_view(argv[1]) == L"--help")
    {
        usage();
        return 0;
    }
    try
    {
        const std::wstring_view command = argv[1];
        if (argc >= 3 && command != L"as3-api" && !owner &&
            (read_only || !confirm_ownership(command, argv[2])) && !read_only_command(command, argc, argv))
        {
            std::cerr << "Lecture seule / Read-only. Action refusée ou destination existante. "
                         "Confirmez la propriété avec FlashTool --owner <commande> ... si vous êtes propriétaire.\n";
            return 3;
        }
        if (argc == 4 && command == L"as3-api" && std::wstring_view(argv[3]) == L"--constants")
        {
            for (const auto& type : flash::read_as3_library(argv[2]))
            {
                if (!type.declaration.starts_with("public "))
                    continue;
                bool constants_only = true;
                std::map<std::string, std::string_view> constants;
                for (const auto& member : type.members)
                {
                    if (!member.declaration.starts_with("public ") || member.name == type.name)
                        continue;
                    if (!member.declaration.starts_with("public static const "))
                    {
                        constants_only = false;
                        continue;
                    }
                    const auto value = member.declaration.find(" = ");
                    if (value != std::string::npos)
                        constants.emplace(member.name, std::string_view(member.declaration).substr(value + 3));
                }
                if (constants.empty())
                    continue;
                std::cout << "T\t" << type.qualified << '\t' << (constants_only ? "enum" : "mixed") << '\n';
                for (const auto& [name, value] : constants)
                    std::cout << "C\t" << name << '\t' << value << '\n';
            }
        }
        else if (argc == 4 && command == L"as3-api" && std::wstring_view(argv[3]) == L"--event-signatures")
        {
            const auto classes = flash::read_as3_library(argv[2]);
            std::map<std::string_view, std::string_view> parents;
            for (const auto& type : classes)
                parents.emplace(type.qualified, type.base);
            for (const auto& type : classes)
            {
                if (!type.declaration.starts_with("public ") || !type.qualified.starts_with("flash.events."))
                    continue;
                auto parent = std::string_view(type.qualified);
                for (std::size_t depth = 0; depth < classes.size() && parent != "flash.events.Event"; ++depth)
                {
                    const auto match = parents.find(parent);
                    if (match == parents.end() || match->second.empty()) break;
                    parent = match->second;
                }
                if (parent != "flash.events.Event") continue;
                std::cout << "T\t" << type.qualified << '\t' << type.base << '\n';
                for (const auto& member : type.members)
                    if (member.declaration.starts_with("public ") && !member.declaration.starts_with("public static "))
                        std::cout << "D\t" << member.name << '\t' << member.declaration << '\n';
            }
        }
        else if (argc == 3 && command == L"as3-api")
        {
            std::map<std::string, std::map<std::pair<bool, std::string>, std::string_view>> catalog;
            const auto classes = flash::read_as3_library(argv[2]);
            for (const auto& type : classes)
            {
                if (!type.declaration.starts_with("public "))
                    continue;
                auto& members = catalog[type.qualified];
                for (const auto& member : type.members)
                {
                    if ((!type.interface_type && !member.as3_namespace && !member.declaration.starts_with("public ")) ||
                        member.name == type.name)
                        continue;
                    auto name = std::string_view(member.name);
                    const auto accessor = name.starts_with("get ") || name.starts_with("set ");
                    if (accessor) name.remove_prefix(4);
                    const auto kind = accessor ? "accessor" : member.method ? "method" :
                        member.declaration.find("const ") == std::string::npos ? "variable" : "constant";
                    const auto modifiers = std::string_view(member.declaration).substr(0, member.declaration.find_first_of(":("));
                    members.insert_or_assign({modifiers.find("static ") != std::string_view::npos, std::string(name)}, kind);
                }
            }
            for (const auto& [qualified, members] : catalog)
            {
                std::cout << "T\t" << qualified << '\n';
                for (const auto& [key, kind] : members)
                    std::cout << "M\t" << (key.first ? "S" : "I") << '\t' << key.second << '\t' << kind << '\n';
            }
        }
        else if (argc == 3 && command == L"abc-opcodes")
        {
            const auto movie = flash::Movie::open(argv[2]);
            std::map<std::string, std::size_t, std::less<>> counts;
            for (std::size_t tag = 0; tag < movie.tags().size(); ++tag)
            {
                if (movie.tags()[tag].code != 72 && movie.tags()[tag].code != 82)
                    continue;
                const flash::AbcModule abc(flash::abc_bytecode(movie, tag));
                for (const auto& method : abc.methods())
                {
                    if (!method.code_size)
                        continue;
                    std::istringstream listing(abc.pcode(method.id));
                    for (std::string line; std::getline(listing, line);)
                    {
                        if (!line.starts_with('L'))
                            continue;
                        const auto colon = line.find(':');
                        const auto start = colon == line.npos ? line.npos : line.find_first_not_of(" \t", colon + 1);
                        if (start != line.npos)
                            ++counts[line.substr(start, line.find_first_of(" \t", start) - start)];
                    }
                }
            }
            for (const auto& op : flash::script::opcodes)
                if (!op.name.empty())
                {
                    const auto found = counts.find(op.name);
                    std::cout << std::format("{:02X}\t{}\t{}\t{}\n", op.value, op.name,
                        found == counts.end() ? 0 : found->second, op.unknown_operands ? "internal" : "known");
                }
        }
        else if ((argc == 6 && command == L"references") || (argc == 8 && command == L"rename-symbol"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto symbol = flash::symbol_at(movie, argv[3], index_of(argv[4]), index_of(argv[5]));
            if (command == L"references")
            {
                const auto report = flash::references(movie, symbol);
                for (const auto& hit : report.hits)
                    std::cout << std::format("{}\t{}\t{}\t{}\t{}\n", hit.tag, utf8(hit.location),
                        hit.line, hit.column, utf8(hit.excerpt));
                if (report.skipped) std::cerr << std::format("{} skipped\n",report.skipped);
            }
            else
            {
                if (std::filesystem::exists(argv[7]) && std::filesystem::equivalent(argv[2],argv[7]))
                    throw std::runtime_error("Choose a separate output file.");
                const auto edited = flash::rename_symbol(movie, symbol, argv[6]);
                flash::write_file(argv[7], edited.compressed());
            }
        }
        else if (argc >= 4 && command == L"search")
        {
            flash::SearchOptions options;
            for (int i = 4; i < argc; ++i)
            {
                const std::wstring_view option = argv[i];
                if (option == L"--regex") options.regex = true;
                else if (option == L"--case") options.match_case = true;
                else if (option == L"--source") options.area = flash::SearchArea::source;
                else if (option == L"--references") options.area = flash::SearchArea::references;
                else if (option == L"--pcode") options.area = flash::SearchArea::instructions;
                else if (option == L"--text") options.area = flash::SearchArea::text;
                else if (option == L"--constants") options.area = flash::SearchArea::constants;
                else if (option == L"--tags") options.area = flash::SearchArea::tags;
                else throw std::runtime_error("Option de recherche inconnue.");
            }
            const auto movie = flash::Movie::open(argv[2]);
            const auto report = flash::search_movie(movie, argv[3], options);
            for (const auto& hit : report.hits)
                std::cout << std::format("{}\t{}\t{}\t{}\t{}\t{}\n", hit.tag, utf8(flash::search_area_name(hit.area)),
                    utf8(hit.location), hit.line, hit.column, utf8(hit.excerpt));
            if (report.truncated || report.skipped)
                std::cerr << std::format("{} résultats affichés; {} entrées illisibles{}\n",
                    report.hits.size(), report.skipped, report.truncated ? "; limite atteinte" : "");
        }
        else if (argc == 3 && (command == L"info" || command == L"list"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            if (command == L"info")
                std::cout << flash::summarize(movie);
            else
            {
                for (std::size_t i = 0; i < movie.tags().size(); ++i)
                {
                    const auto& tag = movie.tags()[i];
                    std::cout << std::format("{}\t{}\t{}\t{}\t{}\t{}\n", i, tag.code, flash::tag_name(tag.code), tag.size,
                        tag.parent ? std::to_string(*tag.parent) : "-", tag.name);
                }
            }
        }
        else if (argc == 4 && (command == L"inspect" || command == L"disasm" || command == L"decompile"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto index = index_of(argv[3]);
            if (command == L"inspect")
                std::cout << flash::inspect(movie, index) << '\n' << flash::hex_dump(movie.data(index));
            else if (command == L"disasm")
                std::cout << flash::disassemble(movie, index);
            else
                std::cout << flash::decompile(movie, index);
        }
        else if (argc == 4 && command == L"unpack")
        {
            const auto movie = flash::Movie::open(argv[2]);
            flash::write_file(argv[3], movie.uncompressed());
        }
        else if (argc == 4 && command == L"compress")
            flash::write_file(argv[3], flash::Movie::open(argv[2]).compressed());
        else if (argc == 4 && command == L"export-xml")
            flash::write_text(argv[3], flash::Movie::open(argv[2]).export_xml());
        else if ((argc == 4 && (command == L"export-all" || command == L"export-project")) ||
            (argc == 5 && command == L"export-visuals"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto report = command == L"export-visuals" ? flash::export_visuals(movie, argv[3], argv[4]) :
                command == L"export-all" ? flash::export_all(movie, argv[3]) : flash::export_project(movie, argv[3]);
            std::cout << std::format("{} fichiers exportés, {} tags en échec.\n", report.files, report.failed);
            for (const auto& error : report.errors)
                std::cerr << error << '\n';
            return report.failed ? 3 : 0;
        }
        else if (argc == 4 && command == L"export-fla")
        {
            const auto report = flash::export_fla(flash::Movie::open(argv[2]), argv[3], argv[2]);
            std::cout << std::format("Projet Adobe Animate : {} fichiers, {} avertissements.\n", report.files, report.failed);
            for (const auto& error : report.errors)
                std::cerr << error << '\n';
            return report.failed ? 3 : 0;
        }
        else if (argc == 4 && command == L"export-html5-classes")
        {
            flash::write_text(argv[3], flash::html5_classes(flash::Movie::open(argv[2])));
        }
        else if (argc >= 4 && argc <= 6 && command == L"export-html5")
        {
            const auto options = web_options(argc, argv);
            const auto report = flash::export_html5_file(argv[2], argv[3], options.context,
                flash::WebLanguage::french, options.backend);
            std::cout << std::format("Projet HTML5 : {} fichiers et {} points de portage (LISEZ-MOI.txt).\n", report.files, report.failed);
            for (const auto& warning : report.adaptations) std::cout << warning << '\n';
            if (!report.log_file.empty())
                std::cout << "Journal d’export : " << utf8(report.log_file.wstring()) << '\n';
            return report.failed ? 3 : 0;
        }
        else if (argc >= 4 && argc <= 6 && command == L"export-html5-workspace")
        {
            const auto options = web_options(argc, argv);
            const auto report = flash::export_html5_workspace(argv[2], argv[3], options.context, {}, [](auto done, auto total)
                {
                    if (!done || done == total || done % 100 == 0)
                        std::cerr << std::format("HTML5 : {}/{}\n", done, total);
                }, flash::WebLanguage::french, options.backend);
            std::cout << std::format("{} SWF exportés, {} avec des points de portage, {} échecs.\n",
                report.converted, report.partial, report.failed);
            if (report.adapted_only)
                std::cout << std::format("{} SWF avec adaptations web uniquement. Consultez le journal.\n", report.adapted_only);
            if (!report.log_file.empty())
                std::cout << "Journal d’export : " << utf8(report.log_file.wstring()) << '\n';
            return report.failed ? 3 : 0;
        }
        else if (argc == 4 && command == L"abc-list")
        {
            const auto movie = flash::Movie::open(argv[2]);
            const flash::AbcModule abc(flash::abc_bytecode(movie, index_of(argv[3])));
            for (const auto& method : abc.methods())
                std::cout << std::format("{}\t{}\t{}\t{}\n", method.id, method.owner, method.signature,
                    method.code_size ? std::to_string(*method.code_size) : "-");
        }
        else if (argc == 3 && command == L"obfuscation-info")
        {
            const auto detection = flash::detect_as3_obfuscation(flash::Movie::open(argv[2]));
            std::cout << detection.methods + detection.identifiers << '\n';
        }
        else if (argc >= 4 && argc <= 8 && command == L"deobfuscate")
        {
            const auto destination = std::filesystem::absolute(argv[3]);
            const auto original = std::filesystem::absolute(argv[2]);
            if (CompareStringOrdinal(destination.c_str(), -1, original.c_str(), -1, TRUE) == CSTR_EQUAL ||
                (std::filesystem::exists(destination) && std::filesystem::equivalent(destination, original)))
                throw std::runtime_error("Choisissez une copie du SWF comme destination.");
            const auto movie = flash::Movie::open(original);
            bool strings = false, names = false;
            auto count = argc;
            while (count > 4)
            {
                const std::wstring_view flag = argv[count - 1];
                if (flag == L"--strings" && !strings)
                    strings = true;
                else if (flag == L"--names" && !names)
                    names = true;
                else
                    break;
                --count;
            }
            if (count > 6)
                throw std::runtime_error("Arguments de désobfuscation invalides.");
            const auto tag = count >= 5 ? std::optional{index_of(argv[4])} : std::nullopt;
            const auto type = count == 6 ? std::optional{index_of(argv[5])} : std::nullopt;
            auto result = flash::deobfuscate_as3(movie, tag, type);
            if (names)
            {
                auto renamed = flash::rename_as3_identifiers(result.movie ? *result.movie : movie);
                if (renamed.movie)
                    result.movie = std::move(renamed.movie);
                result.report.renamed_identifiers = renamed.report.renamed_identifiers;
            }
            if (strings)
            {
                auto simplified = flash::simplify_as3_strings(result.movie ? *result.movie : movie, tag, type);
                if (simplified.movie)
                    result.movie = std::move(simplified.movie);
                result.report.resolved_strings = simplified.report.resolved_strings;
            }
            if (result.movie)
            {
                if (movie.header().compression == 'C')
                    flash::write_file(destination, result.movie->compressed());
                else
                    flash::write_file(destination, result.movie->uncompressed());
            }
            const auto& report = result.report;
            std::cout << std::format("{} méthodes nettoyées, {} instructions inaccessibles retirées, {} branchements constants simplifiés, {} méthodes ignorées.\n",
                report.changed_methods, report.removed_instructions, report.constant_branches, report.skipped_methods);
            if (strings)
                std::cout << std::format("{} appels remplacés par des chaînes littérales.\n", report.resolved_strings);
            if (names)
                std::cout << std::format("{} identifiants renommés.\n", report.renamed_identifiers);
        }
        else if (argc == 4 && command == L"abc-audit")
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto original = flash::abc_bytecode(movie, index_of(argv[3]));
            const flash::AbcModule abc(original);
            std::size_t exact = 0, rewritten = 0, failed = 0;
            for (const auto& method : abc.methods())
            {
                if (!method.code_size)
                    continue;
                try
                {
                    const auto rebuilt = abc.replace_method(method.id, abc.pcode(method.id));
                    ++rewritten;
                    if (std::ranges::equal(original, rebuilt))
                        ++exact;
                }
                catch (const std::exception& error)
                {
                    if (++failed <= 12)
                        std::cerr << std::format("Méthode {} : {}\n", method.id, error.what());
                }
            }
            std::cout << std::format("{} corps réassemblés, {} strictement identiques, {} en échec.\n",
                rewritten, exact, failed);
            return failed ? 3 : 0;
        }
        else if (argc == 4 && command == L"abc-coverage")
        {
            const auto movie = flash::Movie::open(argv[2]);
            const flash::AbcModule abc(flash::abc_bytecode(movie, index_of(argv[3])));
            std::size_t source = 0, fallback = 0, declarations = 0;
            for (const auto& method : abc.methods())
                if (method.code_size)
                {
                    if (abc.declares_classes(method.id))
                    {
                        ++declarations;
                        continue;
                    }
                    if (const auto error = abc.source_problem(method.id))
                    {
                        ++fallback;
                        std::cout << std::format("{}\t{}\t{}\n", method.id, method.owner, *error);
                    }
                    else
                        ++source;
                }
            std::cout << std::format("{} corps reconstruits, {} scripts d’initialisation restitués en déclarations, {} replis vers le P-code.\n",
                source, declarations, fallback);
        }
        else if ((argc == 4 && command == L"abc-classes") || (argc == 5 && command == L"abc-class"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const flash::AbcModule abc(flash::abc_bytecode(movie, index_of(argv[3])));
            if (command == L"abc-class")
                std::cout << abc.decompile_class(index_of(argv[4])).text;
            else
                for (std::size_t i = 0; i < abc.classes().size(); ++i)
                    std::cout << std::format("{}\t{}\t{}\n", i, abc.classes()[i].qualified, abc.classes()[i].members.size());
        }
        else if ((argc == 5 && (command == L"abc-pcode" || command == L"abc-simplify" || command == L"abc-graph" ||
            command == L"abc-source" || command == L"image" || command == L"text-svg")) || (argc == 6 && command == L"image"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto tag = index_of(argv[3]);
            if (command == L"text-svg")
                flash::write_file(argv[4], flash::text_svg(movie, tag).bytes);
            else if (command == L"image")
            {
                const auto extension = std::filesystem::path(argv[4]).extension().wstring();
                const auto scale = argc == 6 ? scale_of(argv[5]) : 1.0;
                flash::write_file(argv[4], flash::convert_image(flash::visual_asset(movie, tag), extension, scale).bytes);
            }
            else
            {
                const auto method = index_of(argv[4]);
                if (method >= (1u << 30))
                    throw std::runtime_error("Numéro de méthode hors limites.");
                const flash::AbcModule abc(flash::abc_bytecode(movie, tag));
                const auto id = static_cast<unsigned>(method);
                if (command == L"abc-graph")
                    std::cout << abc.flow_graph(id);
                else if (command == L"abc-source")
                    std::cout << abc.decompile(id);
                else
                    std::cout << abc.pcode(id, command == L"abc-simplify");
            }
        }
        else if (argc == 6 && command == L"abc-replace")
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto updated = flash::replace_abc(movie, index_of(argv[3]), flash::read_file(argv[4]));
            flash::write_file(argv[5], updated.uncompressed());
        }
        else if (argc == 7 && (command == L"abc-edit" || command == L"abc-string"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto tag = index_of(argv[3]), index = index_of(argv[4]);
            if (index >= (1u << 30))
                throw std::runtime_error("Indice ABC hors limites.");
            const flash::AbcModule abc(flash::abc_bytecode(movie, tag));
            const auto input = flash::read_file(argv[5]);
            auto text = input.empty() ? std::string_view{} :
                std::string_view(reinterpret_cast<const char*>(input.data()), input.size());
            if (text.starts_with("\xEF\xBB\xBF"))
                text.remove_prefix(3);
            const auto compiled = command == L"abc-edit" ? abc.replace_method(static_cast<unsigned>(index), text) :
                abc.replace_string(static_cast<unsigned>(index), text);
            const auto updated = flash::replace_abc(movie, tag, compiled);
            flash::write_file(argv[6], updated.uncompressed());
        }
        else if (argc == 4 && command == L"import-xml")
        {
            const auto movie = flash::Movie::import_xml(flash::read_file(argv[2]));
            flash::write_file(argv[3], movie.uncompressed());
        }
        else if ((argc == 8 && command == L"class-edit") || (argc == 7 && command == L"class-new"))
        {
            const bool editing = command == L"class-edit";
            const int name = editing ? 4 : 3;
            const auto movie = flash::Movie::open(argv[2]);
            const auto destination = std::filesystem::absolute(argv[name + 2]);
            if (CompareStringOrdinal(destination.c_str(), -1, std::filesystem::absolute(argv[2]).c_str(), -1, TRUE) == CSTR_EQUAL ||
                (std::filesystem::exists(destination) && std::filesystem::equivalent(destination, argv[2])))
                throw std::runtime_error("Choisissez une copie du SWF comme destination.");
            const auto raw = flash::read_file(argv[name + 1]);
            const std::string source(raw.begin(), raw.end());
            const auto compiler = std::filesystem::absolute(argv[name + 3]);
            const auto compiled = editing ? flash::compile_as3_class(movie, index_of(argv[3]), utf8(argv[name]), source, compiler) :
                flash::add_as3_class(movie, utf8(argv[name]), source, compiler);
            if (movie.header().compression == 'C')
                flash::write_file(destination, compiled.compressed());
            else
                flash::write_file(destination, compiled.uncompressed());
        }
        else if ((argc == 5 || argc == 6) && command == L"sprite-animation")
        {
            const auto path = std::filesystem::path(argv[4]);
            auto extension = path.extension().wstring();
            if (!extension.empty())
                CharLowerBuffW(extension.data(), static_cast<DWORD>(extension.size()));
            const auto formats = std::array{flash::AnimationFormat::gif, flash::AnimationFormat::apng, flash::AnimationFormat::svg};
            const auto format = std::ranges::find_if(formats, [&](auto item) { return flash::animation_extension(item) == extension; });
            if (format == formats.end())
                throw std::runtime_error("Formats d’animation disponibles : GIF, APNG et SVG.");
            const auto movie = flash::Movie::open(argv[2]);
            const auto animation = flash::export_sprite_animation(movie, index_of(argv[3]), *format, argc == 6 ? scale_of(argv[5]) : 1);
            flash::write_file(path, animation.image.bytes);
            if (animation.frames_with_omissions)
                std::cerr << std::format("{} images avec des éléments ou effets omis.\n", animation.frames_with_omissions);
        }
        else if ((argc == 5 && command == L"frame") || (argc == 6 && command == L"sprite-frame"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto sprite = argc == 6 ? std::optional{index_of(argv[3])} : std::nullopt;
            const auto number = index_of(argv[argc - 2]);
            if (number > 65535)
                throw std::runtime_error("Numéro d’image invalide.");
            const auto frame = flash::render_frame(movie, static_cast<unsigned>(number), sprite);
            const auto extension = std::filesystem::path(argv[argc - 1]).extension().wstring();
            flash::write_file(argv[argc - 1], flash::convert_image(frame.image, extension.empty() ? L".svg" : extension).bytes);
            if (frame.omitted)
                std::cerr << std::format("Rendu partiel : {} éléments ou effets omis.\n", frame.omitted);
        }
        else if (argc == 5 && (command == L"export" || command == L"raw"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto index = index_of(argv[3]);
            if (command == L"raw")
                flash::write_file(argv[4], movie.data(index));
            else if (const auto asset = flash::extract(movie, index))
                flash::write_file(argv[4], asset->bytes);
            else
                throw std::runtime_error("Aucun export spécialisé pour ce type de tag.");
        }
        else if (argc == 5 && command == L"font-preview")
        {
            const auto preview = flash::font_svg(flash::Movie::open(argv[2]), index_of(argv[3]));
            flash::write_file(argv[4], preview.bytes);
        }
        else if (argc == 4 && command == L"binary-preview")
            std::cout << flash::binary_preview(flash::Movie::open(argv[2]), index_of(argv[3]));
        else if (argc == 6 && command == L"replace-sound")
        {
            const auto movie = flash::Movie::open(argv[2]).replace_sound(index_of(argv[3]), argv[4]);
            flash::write_file(argv[5], movie.uncompressed());
        }
        else if (argc == 6 && (command == L"replace-binary" || command == L"replace-tag" || command == L"replace-text" ||
            command == L"replace-image"))
        {
            const auto movie = flash::Movie::open(argv[2]);
            const auto index = index_of(argv[3]);
            const auto content = flash::read_file(argv[4]);
            const auto updated = [&]
            {
                if (command == L"replace-binary")
                    return movie.replace_binary(index, content);
                if (command == L"replace-tag")
                    return movie.replace_tag(index, content);
                if (command == L"replace-image")
                    return movie.replace_image(index, content);
                const std::string_view text = content.empty() ? std::string_view{} :
                    std::string_view(reinterpret_cast<const char*>(content.data()), content.size());
                return movie.replace_text(index, text);
            }();
            flash::write_file(argv[5], updated.uncompressed());
        }
        else
        {
            usage();
            return 2;
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << "Erreur : " << error.what() << '\n';
        return 1;
    }
}
