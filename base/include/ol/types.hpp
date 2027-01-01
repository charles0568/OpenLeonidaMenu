#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ol {

/* A position, direction or speed. It has the layout of the game's own vectors. */
struct alignas(16) Vec3 {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    float w = 0.0F; /* unused by the game */

    constexpr Vec3 &operator+=(const Vec3 &other) {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }

    constexpr Vec3 &operator-=(const Vec3 &other) {
        x -= other.x;
        y -= other.y;
        z -= other.z;
        return *this;
    }

    friend constexpr Vec3 operator+(Vec3 a, const Vec3 &b) { return a += b; }
    friend constexpr Vec3 operator-(Vec3 a, const Vec3 &b) { return a -= b; }
    friend constexpr Vec3 operator*(const Vec3 &v, float factor) {
        return {.x = v.x * factor, .y = v.y * factor, .z = v.z * factor};
    }

    [[nodiscard]] constexpr float lengthSquared() const { return (x * x) + (y * y) + (z * z); }
    [[nodiscard]] float length() const { return __builtin_sqrtf(lengthSquared()); }

    /* Without the height. */
    [[nodiscard]] constexpr Vec3 horizontal() const { return {.x = x, .y = y}; }
    [[nodiscard]] float horizontalLength() const { return __builtin_sqrtf((x * x) + (y * y)); }

    /* The same direction, one metre long. No direction stays none. */
    [[nodiscard]] Vec3 normalized() const {
        const float size = length();
        return size > 0.0F ? *this * (1.0F / size) : Vec3{};
    }

    /* The cosine of the angle between two directions that are one metre long. */
    [[nodiscard]] constexpr float dot(const Vec3 &other) const { return (x * other.x) + (y * other.y) + (z * other.z); }

    [[nodiscard]] constexpr float distanceSquared(const Vec3 &other) const { return (*this - other).lengthSquared(); }
    [[nodiscard]] float distance(const Vec3 &other) const { return (*this - other).length(); }
};

/* The game's name for a person, vehicle or object. An empty one stands for nothing. */
struct Handle {
    uint64_t lo = 0;
    uint64_t hi = 0;

    explicit constexpr operator bool() const { return lo != 0; }
    friend constexpr bool operator==(const Handle &a, const Handle &b) = default;
};

/* The allowed values of a whole-number setting or menu item. */
struct IntRange {
    int32_t min = 0;
    int32_t max = 0;
    int32_t step = 1;
    int32_t initial = 0;
};

struct FloatRange {
    float min = 0.0F;
    float max = 0.0F;
    float step = 1.0F;
    float initial = 0.0F;
    int32_t decimals = 0; /* shown after the point */
};

/* Colors are 0xRRGGBB. This is in their place where there is none. */
inline constexpr uint32_t noColor = UINT32_MAX;

/* A color from its parts, each from 0 to 255. */
constexpr uint32_t rgb(uint32_t red, uint32_t green, uint32_t blue) {
    return (red << 16U) | (green << 8U) | blue;
}

/* Whether black is easier to read on it than white. */
constexpr bool isBright(uint32_t color) {
    constexpr uint32_t middle = 140;
    const uint32_t red = (color >> 16U) & 0xFFU;
    const uint32_t green = (color >> 8U) & 0xFFU;
    const uint32_t blue = color & 0xFFU;
    return ((red * 299) + (green * 587) + (blue * 114)) / 1000 > middle;
}

/* From one color (0) to another (1). */
constexpr uint32_t mixColors(uint32_t from, uint32_t to, float amount) {
    uint32_t mixed = 0;
    for (uint32_t shift = 0; shift < 24; shift += 8) {
        const auto a = static_cast<float>((from >> shift) & 0xFFU);
        const auto b = static_cast<float>((to >> shift) & 0xFFU);
        mixed |= static_cast<uint32_t>(a + ((b - a) * amount)) << shift;
    }
    return mixed;
}

/* The same as rgb with parts from 0 to 1, as effects of the game have them. */
constexpr uint32_t rgbOf(float red, float green, float blue) {
    constexpr float most = 255.0F;
    return rgb(static_cast<uint32_t>(red * most), static_cast<uint32_t>(green * most),
               static_cast<uint32_t>(blue * most));
}

/* The number of elements in an array. */
template <typename T, size_t size> constexpr int32_t count(const T (& /*array*/)[size]) {
    return static_cast<int32_t>(size);
}

/* A view of some elements that are kept elsewhere, such as an array. */
template <typename T> class List {
  public:
    constexpr List() = default;
    constexpr List(T *first, int32_t size) : first_(first), size_(size) {}

    template <size_t size>
    explicit(false) constexpr List(T (&array)[size]) : first_(array), size_(static_cast<int32_t>(size)) {}

    /* One whose elements can be changed also works where they are only read. */
    template <typename Changeable>
        requires(__is_same(T, const Changeable))
    explicit(false) constexpr List(const List<Changeable> &list) : first_(list.begin()), size_(list.size()) {}

    [[nodiscard]] constexpr int32_t size() const { return size_; }
    [[nodiscard]] constexpr bool contains(int32_t index) const { return index >= 0 && index < size_; }
    constexpr T &operator[](int32_t index) const { return first_[index]; }

    [[nodiscard]] constexpr T *begin() const { return first_; }
    [[nodiscard]] constexpr T *end() const { return first_ + size_; }

  private:
    T *first_ = nullptr;
    int32_t size_ = 0;
};

/* The names of a choice: an array of texts that ends with nullptr. */
class Names {
  public:
    constexpr Names() = default;
    explicit(false) constexpr Names(const char *const *first) : first_(first) {}

    /* Names that are the same in every language: see Name in text.hpp. */
    static constexpr Names asTheyAre(const char *const *first) {
        Names names(first);
        names.areTexts_ = false;
        return names;
    }

    /* Whether they are texts of the menu. */
    [[nodiscard]] constexpr bool areTexts() const { return areTexts_; }

    [[nodiscard]] constexpr int32_t size() const {
        int32_t size = 0;
        while (first_[size]) {
            size++;
        }
        return size;
    }

    [[nodiscard]] constexpr bool contains(int32_t index) const { return index >= 0 && index < size(); }
    constexpr const char *operator[](int32_t index) const { return first_[index]; }

  private:
    const char *const *first_ = nullptr;
    bool areTexts_ = true;
};

template <typename T> constexpr T clamp(T value, T min, T max) {
    if (value < min) {
        return min;
    }
    return value > max ? max : value;
}

} // namespace ol
