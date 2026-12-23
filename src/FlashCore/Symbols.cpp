#include "Symbols.hpp"
#include "Abc.hpp"
#include "AbcLink.hpp"
#include "ClassEditing.hpp"
#include <Windows.h>
#include <algorithm>
#include <map>
#include <set>
#include <format>

namespace flash
{
namespace
{
using Text = std::wstring;
using View = std::wstring_view;

Text wide(std::string_view s)
{
    if (s.empty()) return {};
    Text out(s.size(), L'\0');
    out.resize(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size())));
    return out;
}

std::string narrow(View s)
{
    std::string out(s.size()*4, '\0');
    out.resize(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr));
    return out;
}

Text short_name(View qualified) { return Text(qualified.substr(qualified.rfind(L'.') + 1)); }
Text prefix(View qualified) { return Text(qualified.substr(0, qualified.rfind(L'.') + 1)); }
bool ident(wchar_t c) { return c == L'_' || c == L'$' || IsCharAlphaNumericW(c); }

struct Token
{
    View word;
    std::size_t line, column;
    std::optional<unsigned> method;
    bool declaration = false;
};

// Names are resolved in two passes: collect declarations first so a reference
// can precede its declaration, then bind each use to a class or a register.
std::vector<Token> tokenize(View source)
{
    std::vector<Token> out;
    std::size_t line=1, start=0;
    for (std::size_t pos=0; pos<source.size();)
    {
        const auto first=pos;
        const auto c=source[pos++];
        if (c==L'\n') { ++line; start=pos; continue; }
        if (iswspace(c)) continue;
        if (c==L'/' && pos<source.size() && source[pos]==L'/')
        {
            pos=source.find(L'\n',pos);
            continue;
        }
        if (c==L'/' && pos<source.size() && source[pos]==L'*')
        {
            ++pos;
            while (pos<source.size() && !source.substr(pos).starts_with(L"*/"))
            {
                if (source[pos++]==L'\n') { ++line; start=pos; }
            }
            pos+=2;
            continue;
        }
        if (c==L'\'' || c==L'"')
        {
            while (pos<source.size())
            {
                const auto next=source[pos++];
                if (next==c) break;
                if (next==L'\\' && pos<source.size()) ++pos;
            }
            continue;
        }
        if (ident(c)) while (pos<source.size() && ident(source[pos])) ++pos;
        out.push_back({source.substr(first,pos-first),line,first-start+1,{}});
    }
    return out;
}

struct Type
{
    std::size_t tag, index;
    Text base;
    std::map<Text,Text,std::less<>> fields;
    std::set<Text,std::less<>> hidden, statics;
    std::vector<Text> interfaces;
};

struct Index
{
    std::map<std::size_t,AbcModule> modules;
    std::map<Text,Type,std::less<>> types;
    std::set<Text,std::less<>> ambiguous;

    explicit Index(const Movie& movie, std::stop_token stop = {})
    {
        for (std::size_t tag=0;tag<movie.tags().size() && !stop.stop_requested();++tag)
        {
            const auto code=movie.tags()[tag].code;
            if (code!=72 && code!=82) continue;
            const auto& module=modules.try_emplace(tag,abc_bytecode(movie,tag)).first->second;
            std::size_t i=0;
            for (const auto& decl:module.classes())
            {
                Text name=wide(decl.qualified);
                Type type{tag,i++,wide(decl.base)};
                for (const auto& contract:decl.interfaces) type.interfaces.push_back(wide(contract));
                for (const auto& member:decl.members)
                {
                    if (member.name==decl.name || member.declaration.empty()) continue;
                    auto text=wide(member.declaration);
                    auto key=wide(member.name);
                    if (key.starts_with(L"get ") || key.starts_with(L"set ")) key.erase(0,4);
                    if (text.find(L"static ")!=Text::npos) type.statics.insert(key);
                    if (text.starts_with(L"private ")) type.hidden.insert(key);
                    if (text.find(L"function set ")!=Text::npos && type.fields.contains(key)) continue;
                    const auto at=member.method ? text.rfind(L"):") : text.find(L':');
                    auto& field=type.fields[key];
                    if (at!=Text::npos)
                    {
                        const auto begin=at+(member.method?2:1);
                        field=text.substr(begin,text.find_first_of(L" ;=",begin)-begin);
                    }
                }
                if (!types.try_emplace(name,std::move(type)).second) ambiguous.insert(name);
            }
        }
        for (auto& [name,type]:types)
            if (!types.contains(type.base) && types.contains(prefix(name)+type.base)) type.base=prefix(name)+type.base;
    }

    Text inherited_member(Text type,View name) const
    {
        Text result;
        for (std::size_t i=0;i<types.size() && !type.empty();++i)
        {
            auto it=types.find(type);
            if (it==types.end()) break;
            if (it->second.fields.contains(name))
            {
                if (it->second.hidden.contains(name) || it->second.statics.contains(name))
                    return result.empty()?type:result;
                result=type;
            }
            type=it->second.base;
        }
        return result;
    }

    // Public implementations, overrides and calls through an interface share
    // the same contract. Keep private and static names local to their class.
    Text owner(const Text& type,View name) const
    {
        auto result=inherited_member(type,name);
        auto current=types.find(type);
        std::set<Text> visited;
        while (current!=types.end() && visited.insert(current->first).second)
        {
            if (current->second.hidden.contains(name) || current->second.statics.contains(name)) break;
            for (const auto& contract:current->second.interfaces)
            {
                const auto declaration=inherited_member(contract,name);
                if (!declaration.empty()) return declaration;
            }
            current=types.find(current->second.base);
        }
        return result;
    }
};

struct Binding { Symbol symbol; Text type; };

struct Source
{
    const Index& index;
    const Text name;
    const Type& type;
    const AbcModule& module;
    const AbcClass& declaration;
    AbcClassSource code;
    Text source;
    std::vector<Token> tokens;
    std::map<Text,Text,std::less<>> imports;
    std::map<unsigned,std::map<Text,Binding,std::less<>>> locals;
    std::map<std::size_t,std::size_t> pairs;
    std::set<unsigned> nested;
    std::vector<std::size_t> lines{0};

    View word(std::size_t i) const {return i<tokens.size()?tokens[i].word:View{};}

    Text resolve(View key) const
    {
        if (key==short_name(name)) return name;
        if (const auto it=imports.find(key);it!=imports.end()) return it->second;
        if (const auto local=prefix(name)+Text(key);index.types.contains(local)) return local;
        return Text(key);
    }

    Text chain(std::size_t i) const
    {
        std::size_t first=i;
        while (first>=2 && word(first-1)==L"." && !word(first-2).empty() && ident(word(first-2).front())) first-=2;
        if (first==i) return resolve(word(i));
        Text result;
        for (;first<=i;++first) result+=word(first);
        return result;
    }

    Source(const Index& db,Text qualified) : index(db), name(std::move(qualified)),type(index.types.at(name)),
        module(index.modules.at(type.tag)),declaration(module.classes().at(type.index)),
        code(module.decompile_class(type.index)),source(wide(code.text)),tokens(tokenize(source))
    {
        for (std::size_t i=0;i<source.size();++i) if(source[i]==L'\n') lines.push_back(i+1);
        std::vector<std::size_t> open;
        std::map<std::size_t,std::pair<std::size_t,unsigned>> ranges;
        for (std::size_t i=0;i<declaration.members.size();++i)
        {
            auto method=declaration.members[i].method;
            const auto& range=code.members.at(i);
            if (method && range.past_last_line>range.first_line)
                ranges[range.first_line]={range.past_last_line,*method};
        }
        std::map<unsigned,unsigned> params;
        for (std::size_t i=0;i<tokens.size();++i)
        {
            auto& t=tokens[i];
            auto it=ranges.upper_bound(t.line);
            if (it!=ranges.begin() && t.line<(--it)->second.first) t.method=it->second.second;
            if (t.word==L"(") open.push_back(i);
            if (t.word==L")" && !open.empty()) {pairs[i]=open.back();open.pop_back();}
            if (t.word==L"import")
            {
                auto end=i+1;
                while (word(end+1)==L".") end+=2;
                if (end<tokens.size()) imports[Text(word(end))]=chain(end);
            }
            const auto prev=word(i-1);
            const bool field=prev==L"var" || prev==L"const";
            const bool function=prev==L"function" || ((prev==L"get" || prev==L"set") && word(i-2)==L"function");
            t.declaration=field || function || prev==L"class" || prev==L"interface";
            if (!t.method) continue;
            const auto method=*t.method;
            if (t.word==L"function" && (word(i+1)==L"(" || t.line!=std::prev(ranges.upper_bound(t.line))->first))
                nested.insert(method);
            const bool parameter=(prev==L"(" || prev==L",") && word(i+1)==L":" && !open.empty() &&
                (word(open.back()-2)==L"function" || word(open.back()-3)==L"function");
            if (!field && !parameter) continue;
            t.declaration=true;
            auto last=i+2;
            while(word(last+1)==L".") last+=2;
            const Text hint=word(i+1)==L":" && last<tokens.size()?chain(last):L"";
            Symbol sym{parameter?SymbolKind::parameter:SymbolKind::local,name,Text(t.word),type.tag,method,0};
            if (parameter) sym.slot=++params[method];
            locals[method].emplace(sym.name,Binding{sym,hint});
        }
    }

    std::optional<Binding> bind(std::size_t i,unsigned depth=0) const
    {
        if (i>=tokens.size() || depth>32) return {};
        auto& t=tokens[i];
        if (t.word==L")")
        {
            auto it=pairs.find(i);
            if (it==pairs.end()) return {};
            if (word(i-2)==L"as") return bind(i-1,depth+1);
            return bind(it->second-1,depth+1);
        }
        const auto prev=word(i-1);
        if (t.word.empty() || !ident(t.word.front())) return {};
        if (t.word==L"this" || t.word==L"super")
            return Binding{{SymbolKind::type,name,Text(t.word)},t.word==L"this"?name:type.base};
        if (prev!=L"." && t.method)
        {
            const auto scope=locals.find(*t.method);
            if (scope!=locals.end())
                if (auto var=scope->second.find(t.word);var!=scope->second.end()) return var->second;
        }
        const Text qualified=chain(i);
        const bool annotation=prev==L":" && i>=2 && (tokens[i-2].declaration || word(i-2)==L")");
        const bool type_position=annotation || prev==L"as" || prev==L"is" || prev==L"new" || prev==L"extends" ||
            prev==L"implements" || prev==L"import" || prev==L"class" || prev==L"interface" || prev==L"<";
        if (index.types.contains(qualified) || (type_position && imports.contains(t.word)))
            return Binding{{SymbolKind::type,qualified,Text(t.word)},qualified};
        if (type_position && prev!=L"<") return {};
        Text receiver=name;
        if (prev==L".")
        {
            const auto parent=bind(i-2,depth+1);
            if (!parent || parent->type.empty()) return {};
            receiver=parent->type;
        }
        auto owner=index.owner(receiver,t.word);
        if (owner.empty()) return {};
        auto hint=index.types.at(owner).fields.at(Text(t.word));
        if (!index.types.contains(hint)) hint=resolve(hint);
        return Binding{{SymbolKind::member,owner,Text(t.word)},hint};
    }
};

bool matches(const Symbol& left, const Symbol& right)
{
    return left.kind==right.kind && left.owner==right.owner && left.name==right.name &&
        (!left.scoped() || (left.tag==right.tag && left.method==right.method));
}

void ensure_name(View name)
{
    static const std::set<View> reserved{
        L"as",L"break",L"case",L"catch",L"class",L"const",L"continue",L"default",L"delete",L"do",L"else",
        L"extends",L"false",L"final",L"finally",L"for",L"function",L"if",L"implements",L"import",L"in",
        L"instanceof",L"interface",L"internal",L"is",L"native",L"new",L"null",L"override",L"package",
        L"private",L"protected",L"public",L"return",L"static",L"super",L"switch",L"this",L"throw",L"true",
        L"try",L"typeof",L"use",L"var",L"void",L"while",L"with",L"arguments",L"rest",L"namespace",
        L"dynamic",L"each",L"get",L"set",L"yield",L"debugger",L"undefined",L"NaN"};
    if (name.empty() || name.size()>200 || !std::ranges::all_of(name,ident) || iswdigit(name.front()) ||
        reserved.contains(name) || !valid_as3_class_name(narrow(name)))
        throw std::runtime_error("Invalid or reserved ActionScript identifier.");
}

void check_collision(bool collision)
{
    if (collision) throw std::runtime_error("The new name conflicts with another symbol in this scope.");
}
}

Symbol symbol_at(const Movie& movie, View owner, std::size_t line, std::size_t column)
{
    const Index index(movie);
    if (!index.types.contains(owner) || index.ambiguous.contains(owner))
        throw std::runtime_error("Choose a uniquely defined ActionScript 3 class.");
    const Source doc(index,Text(owner));
    for (std::size_t i=0;i<doc.tokens.size();++i)
    {
        const auto& token=doc.tokens[i];
        if (token.line!=line || token.column>column || token.column+token.word.size()<=column) continue;
        auto binding=doc.bind(i);
        if (!binding || token.word==L"this" || token.word==L"super") break;
        auto& sym=binding->symbol;
        if (sym.scoped() && doc.nested.contains(sym.method))
            throw std::runtime_error("Ambiguous closure scope.");
        if (sym.kind==SymbolKind::local)
            sym.slot=doc.module.local_register(sym.method,narrow(sym.name)).value_or(0);
        return sym;
    }
    throw std::runtime_error("Place the caret on a statically identifiable symbol.");
}

SearchReport references(const Movie& movie, const Symbol& target, std::stop_token stop)
{
    Index index(movie,stop);
    SearchReport report;
    // Another open movie can reference a public class supplied at load time.
    // Seed only that declaration, never infer a member from its spelling alone.
    if (!target.scoped() && !index.types.contains(target.owner))
    {
        Type external{movie.tags().size(),0};
        if (target.kind==SymbolKind::member) external.fields[target.name]={};
        index.types.emplace(target.owner,std::move(external));
    }
    for (const auto& [owner,type]:index.types)
    {
        if (stop.stop_requested()) break;
        if (type.tag==movie.tags().size() || (target.scoped() && owner!=target.owner)) continue;
        try
        {
            Source doc(index,owner);
            for (std::size_t i=0;i<doc.tokens.size() && !stop.stop_requested();++i)
            {
                const auto& token=doc.tokens[i];
                if (token.word!=target.name || token.declaration) continue;
                auto binding=doc.bind(i);
                if (!binding || !matches(binding->symbol,target)) continue;
                const auto start=doc.lines.at(token.line-1);
                const auto full=View(doc.source).substr(start,doc.source.find(L'\n',start)-start);
                const auto left=token.column>76 ? token.column-76 : 0;
                SearchHit hit{SearchArea::source,type.tag,type.index,token.method,{}};
                hit.location=owner;
                hit.line=token.line;
                hit.column=token.column;
                hit.highlight=token.column-1-left;
                hit.length=token.word.size();
                hit.excerpt=full.substr(left,hit.highlight+hit.length+120);
                report.hits.push_back(std::move(hit));
            }
        }
        catch (const std::runtime_error&) {++report.skipped;}
    }
    return report;
}

Movie rename_symbol(const Movie& movie, const Symbol& target, View replacement)
{
    ensure_name(replacement);
    if (replacement==target.name) throw std::runtime_error("Choose a different name.");
    const Index index(movie);
    if (!index.types.contains(target.owner) || index.ambiguous.contains(target.owner))
        throw std::runtime_error("External or ambiguous declaration.");
    const auto& declared=index.types.at(target.owner);
    const auto new_class=prefix(target.owner)+Text(replacement);
    if (target.kind==SymbolKind::type) check_collision(index.types.contains(new_class));
    using Plan=script::RenamePlan;
    std::map<std::size_t,Plan> plans;
    std::map<Text,std::size_t> expected_uses;
    const auto prepare=[&](std::size_t tag) -> Plan&
    {
        auto [it,inserted]=plans.try_emplace(tag);
        auto& plan=it->second;
        if (inserted)
        {
            plan.name=narrow(target.name);
            plan.replacement=narrow(replacement);
        }
        return plan;
    };
    if (target.scoped())
    {
        if (!target.slot || target.tag!=declared.tag) throw std::runtime_error("Cannot identify a unique local register.");
        const Source doc(index,target.owner);
        const auto& locals=doc.locals.at(target.method);
        check_collision(locals.contains(replacement) || !index.owner(target.owner,replacement).empty() ||
            doc.imports.contains(replacement) || replacement==short_name(target.owner));
        for (const auto& t:doc.tokens)
            check_collision(t.method==target.method && t.word==replacement);
        auto& plan=prepare(target.tag);
        plan.kind=target.kind==SymbolKind::parameter ? Plan::Kind::parameter : Plan::Kind::local;
        plan.method=target.method;
        plan.slot=target.slot;
    }
    else if (target.kind==SymbolKind::type)
    {
        for (const auto& [tag,module]:index.modules)
        {
            auto& plan=prepare(tag);
            plan.kind=Plan::Kind::type;
            plan.package=narrow(prefix(target.owner));
            if (!plan.package.empty()) plan.package.pop_back();
        }
        check_collision(declared.fields.contains(replacement));
    }
    else
    {
        if (!declared.fields.contains(target.name)) throw std::runtime_error("No editable member.");
        for (const auto& [owner,type]:index.types)
        {
            const bool family=index.owner(owner,target.name)==target.owner;
            if (family)
            {
                check_collision(!index.owner(owner,replacement).empty() || replacement==short_name(owner));
                if (type.fields.contains(target.name))
                {
                    auto& plan=prepare(type.tag);
                    plan.kind=Plan::Kind::member;
                    plan.owners.insert(type.index);
                }
            }
            const Source doc(index,owner);
            std::set<unsigned> selected,other;
            // A static assignment folded into a field declaration still has
            // an initproperty in the class initializer in the original ABC.
            if (family && type.statics.contains(target.name))
                for (const auto& member:doc.declaration.members)
                    if (member.method && member.declaration.empty()) selected.insert(*member.method);
            for (std::size_t i=0;i<doc.tokens.size();++i)
            {
                const auto& t=doc.tokens[i];
                if (t.word!=target.name || t.declaration) continue;
                const auto sym=doc.bind(i);
                if (sym && sym->symbol.scoped()) continue;
                const bool refers=sym && matches(sym->symbol,target);
                if (refers) ++expected_uses[owner];
                if (!t.method)
                {
                    for (const auto& item:doc.declaration.members)
                        if (item.method && item.declaration.empty()) (refers ? selected : other).insert(*item.method);
                    continue;
                }
                if (!refers) {other.insert(*t.method);continue;}
                check_collision(doc.locals.contains(*t.method) && doc.locals.at(*t.method).contains(replacement));
                selected.insert(*t.method);
            }
            for (auto id:selected)
            {
                auto& plan=prepare(type.tag);
                plan.kind=Plan::Kind::member;
                plan.methods.insert(id);
                if (!other.contains(id)) continue;
                plan.mixed.insert(id);
                auto& receivers=plan.receivers[id];
                receivers[0]=family;
                if (doc.locals.contains(id))
                    for (const auto& [name,var]:doc.locals.at(id))
                    {
                        if (!index.types.contains(var.type)) continue;
                        const auto reg=var.symbol.slot ? var.symbol.slot : doc.module.local_register(id,narrow(name)).value_or(0);
                        if (reg) receivers[reg]=index.owner(var.type,target.name)==target.owner;
                    }
            }
        }
    }

    std::optional<Movie> edited;
    for (const auto& [tag,plan]:plans)
    {
        auto data=script::rename_abc(abc_bytecode(movie,tag),plan);
        if (data.empty()) continue;
        const AbcModule verified(data);
        edited=replace_abc(edited ? *edited : movie,tag,data);
    }
    if (!edited) throw std::runtime_error("No writable symbol found.");
    if (target.kind==SymbolKind::type)
        *edited=rename_symbol_links(*edited,narrow(target.owner),narrow(new_class));
    const Index result(*edited);
    if (target.kind==SymbolKind::type)
    {
        if (!result.types.contains(new_class)) throw std::runtime_error("Class verification failed.");
        // A public QName can also serve as the key of an unrelated property.
        // Never accept a class edit that silently rewrites a member's trait.
        for (const auto& [name,type]:index.types)
        {
            const auto& after=result.types.at(name==target.owner?new_class:name);
            for (const auto& [key,unused]:type.fields)
                if (!after.fields.contains(key)) throw std::runtime_error("Ambiguous shared class and member name.");
        }
    }
    if (target.kind==SymbolKind::member)
    {
        if (!result.types.at(target.owner).fields.contains(replacement))
            throw std::runtime_error("Member verification failed.");
        // Rebind the actual rewritten ABC. A method omitted by the planner
        // (for example a nested closure) must not leave a dangling use.
        auto renamed=target;
        renamed.name=replacement;
        for (const auto& [owner,expected]:expected_uses)
        {
            const Source doc(result,owner);
            std::size_t actual=0;
            for (std::size_t i=0;i<doc.tokens.size();++i)
            {
                if (doc.tokens[i].declaration || doc.tokens[i].word!=replacement) continue;
                if (auto use=doc.bind(i);use && matches(use->symbol,renamed)) ++actual;
            }
            if (actual!=expected)
                throw std::runtime_error("Could not verify every reference. No changes were made.");
        }
    }
    if (target.scoped())
    {
        const Source doc(result,target.owner);
        if (!doc.locals.contains(target.method) || !doc.locals.at(target.method).contains(replacement))
            throw std::runtime_error("Register verification failed.");
    }
    return std::move(*edited);
}
}
