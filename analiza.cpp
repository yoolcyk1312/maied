#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using Vector = std::vector<double>;
constexpr int predictors = 15;
constexpr int target = 15;
constexpr int folds = 5;
const std::array<std::string, 21> columns = {
    "days_since_last_lesson", "homework_score", "teacher_focus", "teacher_understanding",
    "teacher_activity", "teacher_engagement", "teacher_independence", "teacher_lesson_effect",
    "total_tasks", "independent_task_rate", "student_understanding", "student_satisfaction",
    "student_readiness", "student_energy", "student_memory", "control_average",
    "independent_correct_tasks", "control_theory", "control_formulas", "control_tasks",
    "target_effect_maintained"
};
const std::array<std::string, predictors> labels = {
    "Odstęp od poprzedniej lekcji", "Praca domowa", "Skupienie (nauczyciel)",
    "Zrozumienie (nauczyciel)", "Aktywność (nauczyciel)", "Zaangażowanie (nauczyciel)",
    "Samodzielność (nauczyciel)", "Efekt lekcji (nauczyciel)", "Liczba zadań",
    "Udział samodzielnych rozwiązań", "Zrozumienie (uczeń)", "Satysfakcja (uczeń)",
    "Gotowość (uczeń)", "Energia (uczeń)", "Zapamiętanie (uczeń)"
};

struct Lesson {
    std::string student;
    std::array<double, columns.size()> values;
};

std::vector<std::string> fields(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> result;
    for (std::string cell; std::getline(stream, cell, ';');) result.push_back(cell);
    if (!line.empty() && line.back() == ';') result.emplace_back();
    return result;
}

double number(std::string cell) {
    std::replace(cell.begin(), cell.end(), ',', '.');
    std::size_t consumed = 0;
    double value = std::stod(cell, &consumed);
    if (consumed != cell.size() || !std::isfinite(value))
        throw std::runtime_error("Nieprawidłowa wartość liczbowa: " + cell);
    return value;
}

std::ofstream output(const fs::path& name) {
    std::ofstream stream(name);
    if (!stream) throw std::runtime_error("Nie można zapisać: " + name.string());
    stream.exceptions(std::ios::badbit | std::ios::failbit);
    stream << std::setprecision(16);
    return stream;
}

std::string isoDate(const std::string& date) {
    int day, month, year;
    char first, second;
    std::istringstream stream(date);
    if (!(stream >> day >> first >> month >> second >> year) ||
        first != '.' || second != '.' || stream.peek() != EOF ||
        !std::chrono::year_month_day{std::chrono::year(year),
             std::chrono::month(month), std::chrono::day(day)}.ok()) return {};
    std::ostringstream iso;
    iso << std::setfill('0') << std::setw(4) << year << '-' << std::setw(2) << month
        << '-' << std::setw(2) << day;
    return iso.str();
}

std::vector<Lesson> load(const fs::path& file, const fs::path& out) {
    std::ifstream stream(file);
    std::string line;
    if (!std::getline(stream, line)) throw std::runtime_error("Brak danych wejściowych.");
    if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
    if (line.ends_with('\r')) line.pop_back();
    auto header = fields(line);
    std::map<std::string, std::size_t> index;
    for (std::size_t i = 0; i < header.size(); ++i) index.emplace(header[i], i);
    for (const auto& name : columns) index.at(name);
    for (const auto* name : {"date", "student_id", "record_id"}) index.at(name);

    std::vector<Lesson> lessons;
    std::set<std::string> rows, ids, students;
    std::set<std::pair<std::string, std::string>> studentDays;
    std::map<double, std::set<double>> classesByScore;
    int missing = 0, badDates = 0, duplicates = 0, duplicateIds = 0, duplicateDays = 0;
    int badScores = 0, badCounts = 0, badShares = 0, badMeans = 0;
    int badLabels = 0, badGaps = 0, longGaps = 0;
    using Day = std::chrono::sys_days;
    std::map<std::string, std::map<Day, double>> history;
    std::string first, last;
    while (std::getline(stream, line)) {
        if (line.ends_with('\r')) line.pop_back();
        auto row = fields(line);
        if (row.size() != header.size()) throw std::runtime_error("Nieprawidłowa liczba pól w CSV.");
        missing += std::count(row.begin(), row.end(), "");
        const auto& date = row[index.at("date")];
        const auto iso = isoDate(date);
        badDates += iso.empty();
        if (!iso.empty()) {
            if (first.empty() || iso < first) first = iso;
            if (last.empty() || iso > last) last = iso;
        }
        Lesson lesson{row[index.at("student_id")], {}};
        if (lesson.student.empty() || row[index.at("control_average")].empty())
            throw std::runtime_error("Brak identyfikatora ucznia lub wyniku kontroli.");
        for (std::size_t i = 0; i < columns.size(); ++i) {
            const auto& cell = row[index.at(columns[i])];
            lesson.values[i] = cell.empty() ? NAN : number(cell);
        }
        auto& v = lesson.values;
        if (!std::isfinite(v[20])) throw std::runtime_error("Brak etykiety kontroli.");
        for (int i : {1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 13, 14, 17, 18, 19})
            badScores += v[i] < 0 || v[i] > 4 || (std::isfinite(v[i]) && std::trunc(v[i]) != v[i]);
        badCounts += v[16] > v[8] || v[16] < 0 || v[8] < 0 ||
            (std::isfinite(v[16]) && std::trunc(v[16]) != v[16]) ||
            (std::isfinite(v[8]) && std::trunc(v[8]) != v[8]);
        badLabels += v[20] != 0 && v[20] != 1;
        badGaps += std::isfinite(v[0]) && (v[0] < 0 || std::trunc(v[0]) != v[0]);
        longGaps += v[0] > 30;
        if (!iso.empty()) {
            using namespace std::chrono;
            const Day lessonDay = year(std::stoi(iso.substr(0, 4))) /
                month(std::stoi(iso.substr(5, 2))) / std::chrono::day(std::stoi(iso.substr(8, 2)));
            history[lesson.student].emplace(lessonDay, v[0]);
        }
        const double share = v[8] > 0 ? v[16] / v[8] : NAN;
        badShares += std::abs(v[9] - share) > .00500001;
        badMeans += std::abs(v[target] - (v[17] + v[18] + v[19]) / 3) > .00500001;
        v[9] = share;
        duplicates += !rows.insert(line).second;
        duplicateIds += !ids.insert(row[index.at("record_id")]).second;
        duplicateDays += !studentDays.emplace(lesson.student, iso.empty() ? date : iso).second;
        students.insert(lesson.student);
        classesByScore[v[target]].insert(v[20]);
        lessons.push_back(lesson);
    }
    if (students.size() < folds) throw std::runtime_error("Za mało grup do walidacji.");
    int checkedGaps = 0, mismatchedGaps = 0;
    for (const auto& entry : history) {
        const auto& days = entry.second;
        auto previous = days.begin();
        for (auto current = std::next(previous); current != days.end(); ++current) {
            if (std::isfinite(current->second)) {
                ++checkedGaps;
                mismatchedGaps += (current->first - previous->first).count() != current->second;
            }
            previous = current;
        }
    }
    auto audit = output(out / "audyt.csv");
    audit << ",wartość\nrekordy," << lessons.size() << "\nkolumny," << header.size()
          << "\nuczniowie," << students.size() << "\npoczątek," << first << "\nkoniec," << last
          << "\nbraki," << missing << "\nbłędne daty," << badDates
          << "\nduplikaty wierszy," << duplicates << "\npowtórzone identyfikatory," << duplicateIds
          << "\npowtórzone pary uczeń–dzień," << duplicateDays << "\noceny poza skalą," << badScores
          << "\nniespójne liczby zadań," << badCounts << "\nniespójne udziały zadań," << badShares
          << "\nniespójne średnie kontroli," << badMeans
          << "\nbłędne etykiety," << badLabels
          << "\nbłędne wartości odstępu," << badGaps
          << "\nporównane odstępy z datami," << checkedGaps
          << "\nodstępy niezgodne z datami," << mismatchedGaps
          << "\nprzerwy powyżej 30 dni," << longGaps
          << "\nliczba wyników kontroli z obiema etykietami,"
          << std::count_if(classesByScore.begin(), classesByScore.end(),
              [](const auto& pair) { return pair.second.size() == 2; }) << '\n';
    if (badDates || duplicates || duplicateIds || duplicateDays || badScores || badCounts ||
        badShares || badMeans || badLabels || badGaps || mismatchedGaps)
        throw std::runtime_error("Dane nie przeszły audytu. Zobacz audyt.csv.");
    return lessons;
}

double mean(const Vector& x) {
    return x.empty() ? NAN : std::accumulate(x.begin(), x.end(), 0.0) / x.size();
}

double sumSquares(const Vector& x, double center) {
    double sum = 0;
    for (double value : x) sum += (value - center) * (value - center);
    return sum;
}

double quantile(const Vector& sorted, double p) {
    if (sorted.empty()) return NAN;
    const double position = p * (sorted.size() - 1);
    const auto i = static_cast<std::size_t>(position);
    return std::lerp(sorted[i], sorted[std::min(i + 1, sorted.size() - 1)], position - i);
}

Vector ranks(const Vector& x) {
    std::vector<std::size_t> order(x.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](auto a, auto b) { return x[a] < x[b]; });
    Vector result(x.size());
    for (std::size_t i = 0; i < x.size();) {
        std::size_t end = i + 1;
        while (end < x.size() && x[order[i]] == x[order[end]]) ++end;
        for (auto j = i; j < end; ++j) result[order[j]] = (i + end + 1) / 2.0;
        i = end;
    }
    return result;
}

double spearman(const Vector& x, const Vector& y) {
    Vector left, right;
    for (std::size_t i = 0; i < x.size(); ++i) {
        if (!std::isfinite(x[i]) || !std::isfinite(y[i])) continue;
        left.push_back(x[i]);
        right.push_back(y[i]);
    }
    left = ranks(left);
    right = ranks(right);
    const double l = mean(left), r = mean(right);
    double cross = 0;
    for (std::size_t i = 0; i < left.size(); ++i) cross += (left[i] - l) * (right[i] - r);
    return cross / std::sqrt(sumSquares(left, l) * sumSquares(right, r));
}

using Groups = std::map<std::string, std::vector<std::size_t>>;
using Data = std::array<Vector, columns.size()>;
using Coefficients = std::array<double, predictors>;

void descriptive(const Data& data, const fs::path& out) {
    auto file = output(out / "rozklady.csv");
    file << ",count,mean,std,min,25%,50%,75%,max,braki\n";
    for (int i : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 18, 19, 15, 20}) {
        Vector sorted;
        for (double value : data[i]) if (std::isfinite(value)) sorted.push_back(value);
        std::sort(sorted.begin(), sorted.end());
        const double average = mean(sorted);
        file << columns[i] << ',' << sorted.size() << ',' << average << ','
             << (sorted.size() > 1 ? std::sqrt(sumSquares(sorted, average) / (sorted.size() - 1)) : NAN);
        for (double probability : {0., .25, .5, .75, 1.}) file << ',' << quantile(sorted, probability);
        file << ',' << data[i].size() - sorted.size() << '\n';
    }
    auto frequencies = output(out / "liczebnosci.csv");
    frequencies << "zmienna,wartosc,n\n";
    for (std::size_t j = 0; j < columns.size(); ++j) {
        std::map<double, int> counts;
        for (double value : data[j]) if (std::isfinite(value)) ++counts[value];
        for (const auto& [value, n] : counts)
            frequencies << columns[j] << ',' << value << ',' << n << '\n';
    }
    std::map<double, int> counts;
    for (double value : data[20]) ++counts[value];
    auto classes = output(out / "klasy.csv");
    classes << "target_effect_maintained,n\n";
    for (const auto& [value, n] : counts) classes << value << ',' << n << '\n';
}

Coefficients ridge(std::array<Coefficients, predictors> matrix, Coefficients rhs) {
    // Cholesky: macierz ZᵀZ + I jest symetryczna i dodatnio określona.
    std::array<Coefficients, predictors> lower{};
    for (int i = 0; i < predictors; ++i) {
        for (int j = 0; j <= i; ++j) {
            double value = matrix[i][j];
            for (int k = 0; k < j; ++k) value -= lower[i][k] * lower[j][k];
            lower[i][j] = i == j ? std::sqrt(value) : value / lower[j][j];
        }
    }
    Coefficients intermediate{}, coefficients{};
    for (int i = 0; i < predictors; ++i) {
        for (int j = 0; j < i; ++j) rhs[i] -= lower[i][j] * intermediate[j];
        intermediate[i] = rhs[i] / lower[i][i];
    }
    for (int i = predictors - 1; i >= 0; --i) {
        for (int j = i + 1; j < predictors; ++j) intermediate[i] -= lower[j][i] * coefficients[j];
        coefficients[i] = intermediate[i] / lower[i][i];
    }
    return coefficients;
}

void validate(const Data& data, const Groups& groups, const fs::path& out) {
    std::vector<std::pair<std::string, std::size_t>> order;
    for (const auto& [student, rows] : groups) order.emplace_back(student, rows.size());
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) {
        return a.second == b.second ? a.first > b.first : a.second > b.second;
    });
    std::array<std::size_t, folds> sizes{}, groupCounts{};
    std::vector<int> foldOf(data[target].size());
    for (const auto& [student, count] : order) {
        const auto fold = std::min_element(sizes.begin(), sizes.end()) - sizes.begin();
        sizes[fold] += count;
        ++groupCounts[fold];
        for (auto row : groups.at(student)) foldOf[row] = static_cast<int>(fold);
    }

    auto results = output(out / "walidacja.csv");
    results << "model,fold,n,grupy,MAE,RMSE,R2\n";
    auto comparison = output(out / "samoocena.csv");
    comparison << "fold,n,MAE_pelny,MAE_bez_samooceny,roznica_bez_minus_pelny\n";
    for (int fold = 0; fold < folds; ++fold) {
        std::vector<std::size_t> train, test;
        for (std::size_t i = 0; i < foldOf.size(); ++i)
            (foldOf[i] == fold ? test : train).push_back(i);
        Vector yTrain, yTest;
        for (auto i : train) yTrain.push_back(data[target][i]);
        for (auto i : test) yTest.push_back(data[target][i]);
        const double intercept = mean(yTrain);

        Coefficients centers{}, scales{}, medians{};
        for (int j = 0; j < predictors; ++j) {
            Vector values;
            for (auto i : train) if (std::isfinite(data[j][i])) values.push_back(data[j][i]);
            std::sort(values.begin(), values.end());
            medians[j] = values.empty() ? 0 : quantile(values, .5);
            values.resize(train.size(), medians[j]);
            centers[j] = mean(values);
            scales[j] = std::sqrt(sumSquares(values, centers[j]) / values.size());
            if (scales[j] < 1e-12) scales[j] = 1;
        }
        auto standardized = [&](std::size_t i) {
            Coefficients z{};
            for (int j = 0; j < predictors; ++j) {
                const double value = std::isfinite(data[j][i]) ? data[j][i] : medians[j];
                z[j] = (value - centers[j]) / scales[j];
            }
            return z;
        };
        std::array<Coefficients, predictors> matrix{};
        Coefficients rhs{};
        for (int j = 0; j < predictors; ++j) matrix[j][j] = 1;
        for (auto i : train) {
            const auto z = standardized(i);
            for (int j = 0; j < predictors; ++j) {
                rhs[j] += z[j] * (data[target][i] - intercept);
                for (int k = 0; k < predictors; ++k) matrix[j][k] += z[j] * z[k];
            }
        }
        const auto coefficients = ridge(matrix, rhs);
        // Wyzerowanie powiązań pięciu cech samooceny odpowiada ich pominięciu.
        for (int j = 10; j < predictors; ++j) {
            for (int k = 0; k < predictors; ++k) matrix[j][k] = matrix[k][j] = 0;
            matrix[j][j] = 1;
            rhs[j] = 0;
        }
        const auto withoutSelfAssessment = ridge(matrix, rhs);
        double fullError = 0, reducedError = 0;
        for (auto i : test) {
            const auto z = standardized(i);
            fullError += std::abs(data[target][i] -
                std::inner_product(z.begin(), z.end(), coefficients.begin(), intercept));
            reducedError += std::abs(data[target][i] -
                std::inner_product(z.begin(), z.end(), withoutSelfAssessment.begin(), intercept));
        }
        comparison << fold + 1 << ',' << test.size() << ',' << fullError / test.size()
                   << ',' << reducedError / test.size() << ',' << (reducedError - fullError) / test.size() << '\n';
        const double total = sumSquares(yTest, mean(yTest));
        for (bool fitted : {false, true}) {
            double absolute = 0, squared = 0;
            for (auto i : test) {
                const auto z = standardized(i);
                const double prediction = fitted
                    ? std::inner_product(z.begin(), z.end(), coefficients.begin(), intercept)
                    : intercept;
                const double error = data[target][i] - prediction;
                absolute += std::abs(error);
                squared += error * error;
            }
            results << (fitted ? "Regresja grzbietowa" : "Średnia treningowa")
                    << ',' << fold + 1 << ',' << test.size() << ',' << groupCounts[fold]
                    << ',' << absolute / test.size() << ',' << std::sqrt(squared / test.size())
                    << ',' << (total > 0 ? 1 - squared / total : NAN) << '\n';
        }
    }
}

Vector correlations(const Data& data, const Groups& groups, const fs::path& out) {
    auto full = output(out / "korelacje.csv");
    for (int i = 0; i <= target; ++i) full << ',' << columns[i];
    full << '\n';
    Vector scores;
    for (int i = 0; i <= target; ++i) {
        full << columns[i];
        for (int j = 0; j <= target; ++j) {
            const double value = spearman(data[i], data[j]);
            full << ',' << value;
            if (j == target) scores.push_back(value);
        }
        full << '\n';
    }

    Data centered = data;
    for (const auto& [student, rows] : groups) {
        for (int j = 0; j <= target; ++j) {
            Vector values;
            for (auto i : rows) if (std::isfinite(data[j][i])) values.push_back(data[j][i]);
            const double average = mean(values);
            for (auto i : rows) centered[j][i] -= average;
        }
    }
    auto within = output(out / "korelacje_po_centrowaniu.csv");
    within << ",control_average\n";
    for (int j = 0; j <= target; ++j)
        within << columns[j] << ',' << spearman(centered[j], centered[target]) << '\n';
    return scores;
}

void plotLabel(std::ostream& file, double x, double y, const char* alignment,
               const std::string& label) {
    file << "\\put(" << x << ',' << y << "){\\makebox(0,0)[" << alignment
         << "]{\\footnotesize " << label << "}}\n";
}

void plotRule(std::ostream& file, double x, double y, double width, double height, bool bar) {
    file << "\\put(" << x << ',' << y << "){"
         << (bar ? "\\color{accent}" : "") << "\\rule{" << width << "pt}{"
         << height << "pt}}\n";
}

void plots(const Vector& targets, const Vector& correlations, const fs::path& out) {
    auto histogram = output(out / "rozklad_kontroli.tex");
    histogram << "\\setlength{\\unitlength}{1pt}\n\\begin{picture}(375,135)\n";
    std::map<double, int> counts;
    for (double value : targets) ++counts[value];
    const int maximum = std::max_element(counts.begin(), counts.end(),
        [](const auto& a, const auto& b) { return a.second < b.second; })->second;
    plotRule(histogram, 38, 29, 320, .5, false);
    plotRule(histogram, 38, 29, .5, 85, false);
    plotLabel(histogram, 40, 124, "l", "Liczba lekcji");
    const int step = std::max(1, (maximum + 3) / 4);
    for (int count = 0; count <= maximum; count += step)
        plotLabel(histogram, 33, 29 + 82.0 * count / maximum, "r", std::to_string(count));
    for (const auto& [score, count] : counts)
        plotRule(histogram, 48 + 74 * score - 6, 30, 12, 82.0 * count / maximum, true);
    for (int score = 0; score <= 4; ++score)
        plotLabel(histogram, 48 + 74 * score, 21, "c", std::to_string(score));
    plotLabel(histogram, 196, 7, "c", "Średni wynik kontroli");
    histogram << "\\end{picture}\n";

    auto bars = output(out / "korelacje_kontrola.tex");
    bars << "\\setlength{\\unitlength}{1pt}\n\\begin{picture}(375,209)\n";
    std::array<int, predictors> order{};
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const double left = std::isfinite(correlations[a]) ? correlations[a] : -2;
        const double right = std::isfinite(correlations[b]) ? correlations[b] : -2;
        return left > right;
    });
    plotRule(bars, 177, 25, 180, .5, false);
    plotRule(bars, 267, 25, .5, 178, false);
    for (int i = 0; i < predictors; ++i) {
        const double y = 197 - 11.6 * i, value = correlations[order[i]];
        plotLabel(bars, 173, y, "r", labels[order[i]]);
        if (std::isfinite(value))
            plotRule(bars, 267 + 90 * std::min(value, 0.0), y - 3, 90 * std::abs(value), 6, true);
    }
    plotLabel(bars, 177, 17, "c", "$-1$");
    plotLabel(bars, 267, 17, "c", "0");
    plotLabel(bars, 357, 17, "c", "1");
    plotLabel(bars, 267, 5, "c", "$\\rho$ Spearmana");
    bars << "\\end{picture}\n";
}

int main(int argc, char** argv) {
    try {
        if (argc != 3) {
            std::cerr << "Użycie: analiza <baza_lekcji.csv> <katalog_wyników>\n";
            return 2;
        }
        const fs::path out = argv[2];
        fs::create_directories(out);
        const auto lessons = load(argv[1], out);
        Data data;
        Groups groups;
        for (std::size_t i = 0; i < lessons.size(); ++i) {
            const auto& lesson = lessons[i];
            groups[lesson.student].push_back(i);
            for (std::size_t j = 0; j < columns.size(); ++j)
                data[j].push_back(lesson.values[j]);
        }
        descriptive(data, out);
        validate(data, groups, out);
        plots(data[target], correlations(data, groups, out), out);
        std::cout << "Zapisano wyniki dla " << lessons.size() << " lekcji.\n";
    } catch (const std::exception& error) {
        std::cerr << "Błąd: " << error.what() << '\n';
        return 1;
    }
}
