//「水泳部の記録管理システム」を作成するためのC++プログラムの例を以下に示します。
// このプログラムは、名前、タイム、日付、自己ベスト、歴代ランキングを管理し、記録を追加、表示、検索する機能を提供します。
// このプログラムは、簡単なコンソールアプリケーションとして実装されています。
//【データ構造】
// レース記録 : 名前(string)、タイム、距離、泳法、日付(string).
//【種目選択】
// 距離を選択: 1.50m 2.100m　3.200m 
// 泳法を選択 : 1.自由形 2.背泳ぎ 3.平泳ぎ 4.バタフライ 5.個人メドレー
// この2つの選択を組み合わせて種目区分(例 : "100ｍ自由形")を決定する
//【タイムの入力・扱い】
// タイムは「分:秒.秒下2桁」形式(例 : "1:02.85" = 1分2秒85)の文字列で入力を受け付ける
// 内部的には合計秒数(double)に変換して保持・比較する(例 : 1 : 02.85 → 62.85秒)
// 表示する際は再び「分:秒.00」形式に変換して出力する
// 日付は "YYYY/MM/DD" 形式(例: "2026/01/24")の文字列で入力・保存する
//【機能】
// 1. 記録入力: 名前、距離、泳法、タイム(分:秒.00形式)、日付を入力して記録を追加
// 2. 自己ベスト自動更新 : 同じ選手・同じ種目区分(距離 + 泳法)で自己ベストなら「自己ベスト更新！」と表示し更新
// 3. 部内歴代ランキング : 種目区分ごとにトップ3を保持し、新記録がランクインしたら更新順位に応じて「歴代○位更新！」と表示して更新
// （タイムが同じ場合は両者表示。）
// 4. 名前検索 : 名前を入力すると、その選手の全レース記録(種目・タイム・日付)を一覧表示
// 5. 名前 + 種目検索 : 名前と種目を両方入力すると、その種目のみの記録(タイム・日付)を一覧表示（タイムが速い順)
// 6. ベスト一覧表示: 名前 best　と入力された場合、
// 通常の名前検索ではなく、その選手の全種目(距離×泳法の組み合わせ全て)における自己ベストタイムの一覧を表示する(記録がない種目は" "と表示)
//【入力バリデーション】
// タイムが「分:秒.00」形式として不正な場合はエラーメッセージを出して再入力させる
// 日付が "YYYY/MM/DD" 形式として不正な場合はエラーメッセージを出して再入力させる
//【データ永続化】
// 全記録・ランキングをCSVファイルに保存し、起動時に読み込む
//【プログラム構成】
// 構造体(Race, Rankingなど)でデータ整理
// 機能ごとに関数分割(記録追加、タイム文字列⇔秒数変換、ベスト判定、ランキング判定、検索、CSV入出力)

// 水泳部の記録管理システム
// 追加機能: 自己ベスト自動判定・更新通知、種目ごとのランキング(トップN)、検索機能
// C++14

#include <iostream>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <regex>
#include <limits>
#include <map>
#include <algorithm>
#include <set>

struct Record {
    std::string name;
    std::string distance; // 例: "100m"
    std::string stroke;   // 例: "自由形"
    double timeSec;       // 合計秒数で内部保持 (例: 62.85)
    std::string date;     // "YYYY/MM/DD"
};

const int TOP_N = 3; // ランキングのトップN

// ヘルパー: 時刻文字列 "M:SS.xx" または "SS.xx" -> 秒数(double)
// 不正なら負値を返す
double parseTimeToSeconds(const std::string& s) {
    std::regex re(R"((?:(\d+):)?([0-5]?\d)(?:\.(\d{1,2}))?)");
    std::smatch m;
    if (!std::regex_match(s, m, re)) return -1.0;
    int minutes = 0;
    if (m[1].matched) minutes = std::stoi(m[1].str());
    int seconds = std::stoi(m[2].str());
    int frac = 0;
    int fracDigits = 0;
    if (m[3].matched) {
        std::string f = m[3].str();
        fracDigits = static_cast<int>(f.size());
        frac = std::stoi(f);
    }
    double fraction = 0.0;
    if (fracDigits == 1) fraction = frac / 10.0;
    else if (fracDigits == 2) fraction = frac / 100.0;
    return minutes * 60.0 + seconds + fraction;
}

// 秒数 -> 表示用 "M:SS.xx"
std::string formatSecondsToTime(double sec) {
    if (sec < 0) return "";
    int minutes = static_cast<int>(sec) / 60;
    double rem = sec - minutes * 60;
    int seconds = static_cast<int>(rem);
    int centi = static_cast<int>((rem - seconds) * 100 + 0.5);
    std::ostringstream oss;
    oss << minutes << ":" << std::setw(2) << std::setfill('0') << seconds << "."
        << std::setw(2) << std::setfill('0') << centi;
    return oss.str();
}

// 単純な日付検証 "YYYY/MM/DD"
bool validateDate(const std::string& d) {
    std::regex re(R"(^\d{4}/\d{2}/\d{2}$)");
    if (!std::regex_match(d, re)) return false;
    int y = std::stoi(d.substr(0, 4));
    int m = std::stoi(d.substr(5, 2));
    int day = std::stoi(d.substr(8, 2));
    if (m < 1 || m > 12) return false;
    if (day < 1 || day > 31) return false;
    (void)y;
    return true;
}

// イベントキー生成 (例: "100m|自由形")
std::string makeEventKey(const std::string& distance, const std::string& stroke) {
    return distance + "|" + stroke;
}

// 指定選手・指定種目の自己ベストを返す (存在しない場合は -1)
double findPersonalBest(const std::vector<Record>& records, const std::string& name, const std::string& eventKey) {
    double best = -1.0;
    for (const auto& r : records) {
        if (r.name == name && makeEventKey(r.distance, r.stroke) == eventKey) {
            if (best < 0 || r.timeSec < best) best = r.timeSec;
        }
    }
    return best;
}

// 指定種目における選手ごとの自己ベスト一覧を返す（速い順）
std::vector<Record> computeEventRanking(const std::vector<Record>& records, const std::string& eventKey) {
    std::map<std::string, Record> bestPerAthlete;
    for (const auto& r : records) {
        if (makeEventKey(r.distance, r.stroke) != eventKey) continue;
        auto it = bestPerAthlete.find(r.name);
        if (it == bestPerAthlete.end() || r.timeSec < it->second.timeSec) {
            bestPerAthlete[r.name] = r;
        }
    }
    std::vector<Record> ranking;
    for (const auto& p : bestPerAthlete) ranking.push_back(p.second);
    std::sort(ranking.begin(), ranking.end(), [](const Record& a, const Record& b) {
        return a.timeSec < b.timeSec;
        });
    return ranking;
}

// CSV 読み書き (簡易実装)
const std::string DB_FILENAME = "records.csv";

void saveRecords(const std::vector<Record>& records) {
    std::ofstream ofs(DB_FILENAME, std::ios::trunc);
    if (!ofs) {
        std::cerr << "ファイル書き込みに失敗しました: " << DB_FILENAME << "\n";
        return;
    }
    ofs << "name,distance,stroke,timeSec,date\n";
    for (const auto& r : records) {
        ofs << r.name << "," << r.distance << "," << r.stroke << "," << std::fixed << std::setprecision(3) << r.timeSec << "," << r.date << "\n";
    }
}

std::vector<Record> loadRecords() {
    std::vector<Record> res;
    std::ifstream ifs(DB_FILENAME);
    if (!ifs) return res;
    std::string line;
    bool first = true;
    while (std::getline(ifs, line)) {
        if (first) { first = false; continue; }
        if (line.empty()) continue;
        std::istringstream iss(line);
        std::string name, distance, stroke, timeStr, date;
        if (!std::getline(iss, name, ',')) continue;
        if (!std::getline(iss, distance, ',')) continue;
        if (!std::getline(iss, stroke, ',')) continue;
        if (!std::getline(iss, timeStr, ',')) continue;
        if (!std::getline(iss, date, ',')) continue;
        double t = 0.0;
        try { t = std::stod(timeStr); }
        catch (...) { t = -1.0; }
        res.push_back({ name, distance, stroke, t, date });
    }
    return res;
}

int selectDistance() {
    std::cout << "距離を選択してください:\n1) 50m\n2) 100m\n3) 200m\n選択番号: ";
    int sel;
    if (!(std::cin >> sel)) { std::cin.clear(); std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n'); return -1; }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    if (sel == 1) return 50;
    if (sel == 2) return 100;
    if (sel == 3) return 200;
    return -1;
}

int selectStroke() {
    std::cout << "泳法を選択してください:\n1) 自由形\n2) 背泳ぎ\n3) 平泳ぎ\n4) バタフライ\n5) 個人メドレー\n選択番号: ";
    int sel;
    if (!(std::cin >> sel)) { std::cin.clear(); std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n'); return -1; }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    if (sel >= 1 && sel <= 5) return sel;
    return -1;
}

std::string strokeName(int sel) {
    switch (sel) {
    case 1: return "自由形";
    case 2: return "背泳ぎ";
    case 3: return "平泳ぎ";
    case 4: return "バタフライ";
    case 5: return "個人メドレー";
    }
    return "";
}

void showAll(const std::vector<Record>& records) {
    if (records.empty()) {
        std::cout << "記録はありません。\n";
        return;
    }
    std::cout << "全記録一覧:\n";
    std::cout << std::left << std::setw(16) << "名前" << std::setw(8) << "距離" << std::setw(10) << "泳法" << std::setw(10) << "タイム" << std::setw(12) << "日付" << "\n";
    std::cout << "----------------------------------------------------------------\n";
    for (const auto& r : records) {
        std::cout << std::left << std::setw(16) << r.name
            << std::setw(8) << r.distance
            << std::setw(10) << r.stroke
            << std::setw(10) << formatSecondsToTime(r.timeSec)
            << std::setw(12) << r.date << "\n";
    }
}

void showRanking(const std::vector<Record>& records) {
    int dist = selectDistance();
    if (dist <= 0) { std::cout << "無効な距離選択。\n"; return; }
    int st = selectStroke();
    if (st <= 0) { std::cout << "無効な泳法選択。\n"; return; }
    std::string eventKey = makeEventKey(std::to_string(dist) + "m", strokeName(st));
    auto ranking = computeEventRanking(records, eventKey);
    if (ranking.empty()) {
        std::cout << "該当種目の記録はありません。\n";
        return;
    }
    std::cout << eventKey << " のランキング（トップ " << TOP_N << "）:\n";
    std::cout << std::left << std::setw(4) << "位" << std::setw(16) << "名前" << std::setw(10) << "タイム" << std::setw(12) << "日付" << "\n";
    std::cout << "--------------------------------------\n";
    int rank = 1;
    for (const auto& r : ranking) {
        if (rank > TOP_N) break;
        std::cout << std::left << std::setw(4) << rank << std::setw(16) << r.name << std::setw(10) << formatSecondsToTime(r.timeSec) << std::setw(12) << r.date << "\n";
        ++rank;
    }
}

void searchByName(const std::vector<Record>& records) {
    std::cout << "検索する名前: ";
    std::string name;
    std::getline(std::cin, name);
    if (name.empty()) { std::cout << "名前は必須です。\n"; return; }
    std::vector<Record> found;
    for (const auto& r : records) if (r.name == name) found.push_back(r);
    if (found.empty()) {
        std::cout << "該当する記録はありません。\n";
        return;
    }
    std::cout << name << " の全記録:\n";
    std::cout << std::left << std::setw(8) << "距離" << std::setw(10) << "泳法" << std::setw(10) << "タイム" << std::setw(12) << "日付" << "\n";
    for (const auto& r : found) {
        std::cout << std::left << std::setw(8) << r.distance << std::setw(10) << r.stroke << std::setw(10) << formatSecondsToTime(r.timeSec) << std::setw(12) << r.date << "\n";
    }
}

void searchByNameAndEvent(const std::vector<Record>& records) {
    std::cout << "検索する名前: ";
    std::string name;
    std::getline(std::cin, name);
    if (name.empty()) { std::cout << "名前は必須です。\n"; return; }
    int dist = selectDistance();
    if (dist <= 0) { std::cout << "無効な距離選択。\n"; return; }
    int st = selectStroke();
    if (st <= 0) { std::cout << "無効な泳法選択。\n"; return; }
    std::string eventKey = makeEventKey(std::to_string(dist) + "m", strokeName(st));
    std::vector<Record> found;
    for (const auto& r : records) {
        if (r.name == name && makeEventKey(r.distance, r.stroke) == eventKey) found.push_back(r);
    }
    if (found.empty()) {
        std::cout << "該当する記録はありません。\n";
        return;
    }
    std::sort(found.begin(), found.end(), [](const Record& a, const Record& b) { return a.timeSec < b.timeSec; });
    std::cout << name << " の " << eventKey << " 記録（速い順）:\n";
    std::cout << std::left << std::setw(10) << "タイム" << std::setw(12) << "日付" << "\n";
    for (const auto& r : found) {
        std::cout << std::left << std::setw(10) << formatSecondsToTime(r.timeSec) << std::setw(12) << r.date << "\n";
    }
}

void showBestList(const std::vector<Record>& records) {
    std::cout << "ベスト一覧を表示する名前: ";
    std::string name;
    std::getline(std::cin, name);
    if (name.empty()) { std::cout << "名前は必須です。\n"; return; }
    std::vector<int> distances = { 50, 100, 200 };
    std::vector<int> strokes = { 1,2,3,4,5 };
    std::cout << name << " の種目別ベスト一覧:\n";
    std::cout << std::left << std::setw(12) << "種目" << std::setw(10) << "タイム" << std::setw(12) << "日付" << "\n";
    for (int d : distances) {
        for (int s : strokes) {
            std::string distStr = std::to_string(d) + "m";
            std::string strokeStr = strokeName(s);
            std::string eventLabel = distStr + " " + strokeStr;
            double best = -1.0;
            std::string bestDate;
            for (const auto& r : records) {
                if (r.name == name && r.distance == distStr && r.stroke == strokeStr) {
                    if (best < 0 || r.timeSec < best) { best = r.timeSec; bestDate = r.date; }
                }
            }
            if (best < 0) {
                std::cout << std::left << std::setw(12) << eventLabel << std::setw(10) << "-" << std::setw(12) << "-" << "\n";
            }
            else {
                std::cout << std::left << std::setw(12) << eventLabel << std::setw(10) << formatSecondsToTime(best) << std::setw(12) << bestDate << "\n";
            }
        }
    }
}

// 記録追加: 自己ベストとランキングの変化を判定して通知
void addRecord(std::vector<Record>& records) {
    Record r;
    std::cout << "選手名: ";
    std::getline(std::cin, r.name);
    if (r.name.empty()) { std::cout << "名前は必須です。\n"; return; }

    int dist = selectDistance();
    if (dist <= 0) { std::cout << "無効な距離選択。\n"; return; }
    r.distance = std::to_string(dist) + "m";

    int st = selectStroke();
    if (st <= 0) { std::cout << "無効な泳法選択。\n"; return; }
    r.stroke = strokeName(st);

    while (true) {
        std::string timeInput;
        std::cout << "タイムを入力 (例 1:02.85 または 62.85): ";
        std::getline(std::cin, timeInput);
        double t = parseTimeToSeconds(timeInput);
        if (t < 0) {
            std::cout << "タイム形式が不正です。再入力してください。\n";
            continue;
        }
        r.timeSec = t;
        break;
    }

    while (true) {
        std::cout << "日付を入力 (YYYY/MM/DD): ";
        std::getline(std::cin, r.date);
        if (!validateDate(r.date)) {
            std::cout << "日付形式が不正です。再入力してください。\n";
            continue;
        }
        break;
    }

    std::string eventKey = makeEventKey(r.distance, r.stroke);
    double oldBest = findPersonalBest(records, r.name, eventKey);
    auto oldRanking = computeEventRanking(records, eventKey);

    // 追加
    records.push_back(r);
    saveRecords(records);

    double newBest = findPersonalBest(records, r.name, eventKey);
    if (oldBest < 0 || newBest < oldBest) {
        std::cout << "自己ベスト更新！ (" << r.name << " - " << r.distance << " " << r.stroke << " " << formatSecondsToTime(newBest) << ")\n";
    }

    auto newRanking = computeEventRanking(records, eventKey);
    auto findPos = [](const std::vector<Record>& ranking, const std::string& name) -> int {
        for (size_t i = 0; i < ranking.size(); ++i) {
            if (ranking[i].name == name) return static_cast<int>(i) + 1;
        }
        return 0;
        };
    int oldPos = findPos(oldRanking, r.name);
    int newPos = findPos(newRanking, r.name);
    if (newPos > 0 && (oldPos == 0 || newPos < oldPos) && newPos <= TOP_N) {
        std::cout << "歴代" << newPos << "位更新！ (" << eventKey << ")\n";
    }

    std::cout << "記録を保存しました: " << r.name << " - " << r.distance << " " << r.stroke << " " << formatSecondsToTime(r.timeSec) << " (" << r.date << ")\n";
}

int main() {
    std::cout << "水泳部 記録管理（自己ベスト・ランキング・検索対応）\n";
    auto records = loadRecords();
    if (!records.empty()) std::cout << "記録を " << records.size() << " 件読み込みました。\n";

    while (true) {
        std::cout << "\nメニュー:\n1) 記録入力\n2) 全記録表示\n3) ランキング表示（種目選択）\n4) 名前検索\n5) 名前 + 種目検索\n6) ベスト一覧表示\n7) 終了\n選択: ";
        int sel;
        if (!(std::cin >> sel)) {
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cout << "無効な入力です。\n";
            continue;
        }
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        switch (sel) {
        case 1:
            addRecord(records);
            break;
        case 2:
            showAll(records);
            break;
        case 3:
            showRanking(records);
            break;
        case 4:
            searchByName(records);
            break;
        case 5:
            searchByNameAndEvent(records);
            break;
        case 6:
            showBestList(records);
            break;
        case 7:
            std::cout << "終了します。\n";
            return 0;
        default:
            std::cout << "無効な選択です。\n";
        }
    }
    return 0;
}
