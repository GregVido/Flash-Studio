#include "FlaMedia.hpp"

#include <Windows.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <xmllite.h>
#include <format>
#include <set>

namespace flash::fla
{
bool valid_xmp(ByteView bytes)
{
    if (bytes.empty() || bytes.size() > max_file_size) return false;
    Microsoft::WRL::ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(bytes.data(), static_cast<UINT>(bytes.size())));
    Microsoft::WRL::ComPtr<IXmlReader> reader;
    if (!stream || FAILED(CreateXmlReader(IID_PPV_ARGS(&reader), nullptr)) ||
        FAILED(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)) ||
        FAILED(reader->SetProperty(XmlReaderProperty_MaxElementDepth, 128)) ||
        FAILED(reader->SetInput(stream.Get()))) return false;
    XmlNodeType node{};
    bool rdf = false;
    HRESULT status;
    while ((status = reader->Read(&node)) == S_OK)
    {
        if (node != XmlNodeType_Element) continue;
        const wchar_t* name{};
        const wchar_t* uri{};
        if (FAILED(reader->GetLocalName(&name, nullptr)) || FAILED(reader->GetNamespaceUri(&uri, nullptr)))
            return false;
        if (name && uri && std::wstring_view(name) == L"RDF" &&
            std::wstring_view(uri) == L"http://www.w3.org/1999/02/22-rdf-syntax-ns#") rdf = true;
    }
    return status == S_FALSE && rdf;
}

// PlaceObject4 carries one AMF3 object. Animate's persistent instance
// properties support strings, signed integers and doubles. Keep other
// payloads intact beside the project rather than flattening object graphs.
std::vector<PersistentField> placement_fields(ByteView bytes)
{
    const auto invalid = [] { throw std::runtime_error("Métadonnées AMF3 non représentables dans XFL."); };
    if (bytes.size() > max_text_size) invalid();
    Reader input(bytes);
    const auto u29 = [&]()
    {
        unsigned n = 0;
        for (int i = 0; i < 3; ++i)
        {
            const auto part = input.u8();
            n = (n << 7) | (part & 127);
            if (!(part & 128)) return n;
        }
        return (n << 8) | input.u8();
    };
    std::vector<std::string_view> strings;
    std::size_t budget = max_text_size;
    const auto text = [&]() -> std::string
    {
        const auto token = u29();
        std::string_view value;
        if (token & 1)
        {
            const auto raw = input.take(token >> 1);
            value = {reinterpret_cast<const char*>(raw.data()), raw.size()};
            if (!value.empty()) strings.push_back(value);
        }
        else
        {
            if ((token >> 1) >= strings.size()) invalid();
            value = strings[token >> 1];
        }
        if (value.size() > budget ||
            (!value.empty() && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                static_cast<int>(value.size()), nullptr, 0)) ||
            std::ranges::any_of(value, [](unsigned char ch) {
            return ch < 32 && ch != '\t' && ch != '\n' && ch != '\r';
        })) invalid();
        budget -= value.size();
        return std::string(value);
    };

    if (input.u8() != 10) invalid();
    const auto traits = u29();
    if ((traits & 7) != 3 || !text().empty() || (traits >> 4) > 4096) invalid();
    std::vector<PersistentField> fields;
    std::set<std::string> seen;
    const auto add = [&](std::string key)
    {
        if (key.empty() || key.starts_with("PUB_PRST_DATA") || fields.size() >= 4096 ||
            !seen.insert(key).second) invalid();
        fields.push_back({std::move(key), {}, {}});
    };
    const auto read_value = [&](PersistentField& field)
    {
        switch (input.u8())
        {
        case 4:
        {
            const auto v = static_cast<int>(u29());
            field.type = "i";
            field.value = std::to_string(v & 0x10000000 ? v - 0x20000000 : v);
            break;
        }
        case 5:
        {
            std::uint64_t raw = 0;
            for (auto v : input.take(8)) raw = (raw << 8) | v;
            const auto n = std::bit_cast<double>(raw);
            if (!std::isfinite(n)) invalid();
            field.type = "d";
            field.value = std::format("{}", n);
            break;
        }
        case 6: field.value = text(); break;
        default: invalid();
        }
    };
    for (unsigned i = 0; i < (traits >> 4); ++i) add(text());
    for (auto& field : fields) read_value(field);
    if (traits & 8)
        for (auto key = text(); !key.empty(); key = text())
        {
            add(std::move(key));
            read_value(fields.back());
        }
    if (input.remaining() || fields.empty()) invalid();
    return fields;
}
}
