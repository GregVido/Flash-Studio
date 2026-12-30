#pragma once
#include "Binary.hpp"

#include <format>

namespace flash::script
{
std::string avm1(ByteView bytes, bool source, std::string_view class_name = {});
std::string avm2(ByteView bytes, bool source);
std::string quote(std::string_view value, std::size_t limit = 1024);
std::string identifier(std::string_view value, std::string_view fallback);

class Output
{
public:
    explicit Output(std::size_t limit = max_text_size) : limit_(limit) {}
    void add(std::string_view text)
    {
        if (text.size() > limit_ - value_.size())
            throw std::runtime_error("Le texte produit dépasse la limite d’export.");
        value_ += text;
    }
    std::string take() && { return std::move(value_); }
    std::size_t size() const noexcept { return value_.size(); }
    void truncate(std::size_t size) { value_.resize(size); }
    void replace(std::size_t offset, std::size_t count, std::string_view text)
    {
        if (offset > value_.size() || count > value_.size() - offset || text.size() > limit_ - (value_.size() - count))
            throw std::runtime_error("Le texte produit dépasse la limite d’export.");
        value_.replace(offset, count, text);
    }
    void insert(std::size_t offset, std::string_view text) { replace(offset, 0, text); }
private:
    std::size_t limit_;
    std::string value_;
};

class Expressions
{
public:
    explicit Expressions(std::size_t limit = 4096) : limit_(limit) {}
    bool empty() const noexcept { return items_.empty(); }
    std::size_t size() const noexcept { return items_.size(); }
    void push(std::string value, std::optional<std::size_t> origin = {})
    {
        push(Value{std::move(value), {}, origin});
    }
    enum class Numeric { unknown, integer, unsigned_integer, number };
    void push_numeric(std::string text, Numeric type)
    {
        push(std::move(text));
        items_.back().numeric = type;
    }
    Numeric numeric() const noexcept
    {
        return items_.empty() ? Numeric::unknown : items_.back().numeric;
    }
    std::optional<std::size_t> top_origin() const noexcept
    {
        return items_.empty() ? std::nullopt : items_.back().origin;
    }
    std::string pop()
    {
        return take().text;
    }
    std::string pop_value();
    bool has_receiver(unsigned arguments, std::string_view receiver) const noexcept
    {
        return arguments < items_.size() && items_[items_.size() - arguments - 1].text == receiver;
    }
    // Only the argument itself is coerced. Never rewrite a number inside a larger expression.
    void boolean_literal(std::size_t depth)
    {
        if (depth >= items_.size()) return;
        auto& value = items_[items_.size() - depth - 1];
        if (value.text == "0" || value.text == "1")
            value = Value{value.text == "0" ? "false" : "true"};
    }
    std::string_view as3_top_value() const
    {
        if (items_.empty())
            throw std::runtime_error("Pile d’expressions incomplète.");
        return items_.back().ungrouped();
    }
    void duplicate()
    {
        if (items_.empty())
            throw std::runtime_error("Pile d’expressions incomplète.");
        push(Value(items_.back()));
    }
    void binary(std::string_view op);
    void negate();
    std::size_t left_operand_size() const noexcept
    {
        return items_.empty() || !items_.back().operator_offset ? 0 : items_.back().operator_offset - 2;
    }
    std::string pop_condition(bool invert);
    void as3_conditional(std::string_view test, std::string_view yes, std::string_view no);
    std::string arguments(unsigned count, bool reverse_pop_order, bool as3 = false);
    std::string as3_list(unsigned count, std::string_view open, std::string_view close);
private:
    struct Value
    {
        std::string text;
        std::optional<unsigned> precedence;
        std::optional<std::size_t> origin;
        std::size_t operator_offset{};
        bool strip_inner_group{};
        Numeric numeric{Numeric::unknown};
        std::string_view ungrouped() const;
    };
    void push(Value value);
    Value take();
    std::size_t limit_;
    std::vector<Value> items_;
};
}
