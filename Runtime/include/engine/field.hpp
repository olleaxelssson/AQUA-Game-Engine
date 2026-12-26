#pragma once
// A long row of values in pages. Copies share the pages, and writing to a page gives the writer its own one: so a copy costs little,
// and so does comparing it with the first one. For the heights of a terrain, where an undo list keeps many copies.
#include <algorithm>
#include <atomic>
#include <compare>
#include <iterator>
#include <memory>
#include <span>
#include <vector>
namespace engine {
template <class T> class Field {
  public:
    static constexpr size_t page = 4096;
    template <class F, class V> struct Walk {
        using iterator_category = std::forward_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = V*;
        using reference = V&;
        F* field = nullptr;
        size_t at = 0;
        V& operator*() const { return (*field)[at]; }
        Walk& operator++() { return ++at, *this; }
        Walk operator++(int) { return {field, at++}; }
        bool operator==(const Walk&) const = default;
    };
    Field() = default;
    explicit Field(std::span<const T> values) : count(values.size()) {
        for (size_t at = 0; at < count; at += page) {
            pages.push_back(std::make_shared<Page>());
            std::ranges::copy(values.subspan(at, std::min(page, count - at)), pages.back()->values);
        }
    }
    size_t size() const { return count; }
    bool empty() const { return !count; }
    void clear() { pages.clear(), count = 0; }
    void assign(size_t n, const T& value) {
        auto one = std::make_shared<Page>();
        std::fill(one->values, one->values + page, value);
        pages.assign((n + page - 1) / page, one), count = n;
    }
    const T& operator[](size_t i) const { return pages[i / page]->values[i % page]; }
    T& operator[](size_t i) { // Also for reading, so use a const one for that.
        auto& p = pages[i / page];
        if (p.use_count() > 1)
            p = std::make_shared<Page>(*p);
        return p->values[i % page];
    }
    auto begin() const { return Walk<const Field, const T>{this, 0}; }
    auto end() const { return Walk<const Field, const T>{this, count}; }
    auto begin() { return Walk<Field, T>{this, 0}; }
    auto end() { return Walk<Field, T>{this, count}; }
    std::vector<T> flat() const {
        std::vector<T> out;
        out.reserve(count);
        for (size_t k = 0; k < pages.size(); k++)
            out.insert(out.end(), part(k).begin(), part(k).end());
        return out;
    }
    size_t parts() const { return pages.size(); }
    std::span<const T> part(size_t k) const { return {pages[k]->values, std::min(page, count - k * page)}; }
    bool shares(const Field& o, size_t k) const { return k < pages.size() && k < o.pages.size() && pages[k] == o.pages[k]; }
    bool operator==(const Field& o) const {
        if (count != o.count)
            return false;
        for (size_t k = 0; k < pages.size(); k++)
            if (!shares(o, k) && !std::ranges::equal(part(k), o.part(k)))
                return false;
        return true;
    }

  private:
    struct Page {
        T values[page];
    };
    std::vector<std::shared_ptr<Page>> pages;
    size_t count = 0;
};
} // namespace engine
