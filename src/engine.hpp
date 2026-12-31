#pragma once
#include <filesystem>
#include <string>
#include <set>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace autocorrect {
enum class Mode { Model, UncachedModel, Dictionary, WeightedModel, LegacyModel };
struct Result {
    std::string text;
    double confidence{};
    unsigned candidates{};
};
class Engine {
public:
    explicit Engine(const std::filesystem::path &data, const std::filesystem::path &protected_words = {});
    std::string preview(std::string_view word) const;
    Result correct(std::string_view word, Mode mode=Mode::Model) const;
    bool build_score_cache(const std::filesystem::path &output) const;
    bool cached() const noexcept { return !candidate_scores_.empty(); }
    bool ready() const noexcept { return ready_; }
    std::size_t vocabulary_size() const noexcept { return words_.size(); }
private:
    Result correct_lower(std::string_view word, Mode mode) const;
    std::vector<unsigned char> model_;
    std::unordered_map<std::string, unsigned> words_;
    std::unordered_set<std::string> protected_;
    std::set<std::string,std::less<>> known_english_;
    std::vector<double> candidate_scores_;
    bool ready_ = false;
};
}
