#pragma once
#include <iostream>
#include <vector>
#include <string>
#include <map>
#include <set>
#include <algorithm>
#include <stdexcept>
#include <iomanip>
#include <sstream>
#include <memory>
#include <utility>

using namespace std;

class AppException : public runtime_error {
public:
    explicit AppException(const string& msg) : runtime_error(msg) {}
};

struct Date {
    int year = 0, month = 0, day = 0;

    Date() = default;
    Date(int y, int m, int d) : year(y), month(m), day(d) {
        if (m < 1 || m > 12 || d < 1 || d > 31)
            throw AppException("Некорректная дата");
    }

    bool operator<(const Date& o) const {
        if (year != o.year) return year < o.year;
        if (month != o.month) return month < o.month;
        return day < o.day;
    }
    bool operator<=(const Date& o) const { return !(o < *this); }

    string str() const {
        ostringstream oss;
        oss << setfill('0') << setw(4) << year << "-"
            << setw(2) << month << "-" << setw(2) << day;
        return oss.str();
    }
};

class FurnitureModel {
protected:
    int id;
    string furnitureName;
    string modelName;
    double price;

public:
    FurnitureModel(int id_, string fname, string mname, double price_)
        : id(id_), furnitureName(move(fname)),
          modelName(move(mname)), price(price_) {
        if (price < 0) throw AppException("Цена < 0");
        if (furnitureName.empty() || modelName.empty())
            throw AppException("Название и модель обязательны");
    }

    virtual ~FurnitureModel() = default;
    virtual string getCategory() const = 0;

    int getId() const { return id; }
    double getPrice() const { return price; }

    string getFullName() const { return furnitureName + " " + modelName; }

    string getInfo() const {
        ostringstream oss;
        oss << "[" << getCategory() << "] ID=" << id << " | "
            << getFullName() << " | "
            << fixed << setprecision(2) << price << " руб.";
        return oss.str();
    }
};

class Desk : public FurnitureModel {
public:
    Desk(int id, string fname, string mname, double price)
        : FurnitureModel(id, move(fname), move(mname), price) {}
    string getCategory() const override { return "Стол"; }
};

class Cabinet : public FurnitureModel {
public:
    Cabinet(int id, string fname, string mname, double price)
        : FurnitureModel(id, move(fname), move(mname), price) {}
    string getCategory() const override { return "Шкаф/тумба"; }
};

class Customer {
    int id;
    string name;
public:
    Customer(int id_, string n) : id(id_), name(move(n)) {
        if (name.empty()) throw AppException("Имя покупателя обязательно");
    }
    int getId() const { return id; }
    const string& getName() const { return name; }
};

class SaleItem {
    int modelId;
    int quantity;
    double priceAtSale;
public:
    SaleItem(int modelId_, int qty, double price)
        : modelId(modelId_), quantity(qty), priceAtSale(price) {
        if (qty <= 0) throw AppException("Количество > 0");
    }
    int getModelId() const { return modelId; }
    int getQuantity() const { return quantity; }
    double lineTotal() const { return quantity * priceAtSale; }
};

class Contract {
    int id;
    int customerId;
    Date signDate;
    vector<SaleItem> items;
public:
    Contract(int id_, int customerId_, Date sign)
        : id(id_), customerId(customerId_), signDate(sign) {}

    int getId() const { return id; }
    int getCustomerId() const { return customerId; }
    const Date& getSignDate() const { return signDate; }
    const vector<SaleItem>& getItems() const { return items; }

    void addItem(const SaleItem& item) { items.push_back(item); }

    double total() const {
        double s = 0;
        for (const auto& it : items) s += it.lineTotal();
        return s;
    }

    // Можно было бы вынести пороги в отдельную таблицу или в конфиг и передавать её в метод,
    // чтобы классификацию можно было менять без правки кода. Но у нас пороги жёстко заданы
    // бизнес-правилом (100 000 и 500 000), поэтому я оставила обычные if-ы: так проще читать,
    // и не нужно тащить лишнюю структуру ради возможности, которая в задаче не нужна.
    // Сложность O(1): два сравнения.
    string classify() const {
        double t = total();
        if (t < 100000) return "Малый";
        if (t < 500000) return "Средний";
        return "Крупный";
    }
};

class FurnitureStore {
    vector<unique_ptr<FurnitureModel>> models;
    vector<Customer> customers;
    vector<Contract> contracts;

    FurnitureModel* findModel(int id) const {
        for (const auto& m : models)
            if (m->getId() == id) return m.get();
        throw AppException("Модель ID=" + to_string(id) + " не найдена");
    }

    const Customer& findCustomer(int id) const {
        for (const auto& c : customers)
            if (c.getId() == id) return c;
        throw AppException("Покупатель ID=" + to_string(id) + " не найден");
    }

public:
    void addModel(unique_ptr<FurnitureModel> m) {
        for (const auto& e : models)
            if (e->getId() == m->getId())
                throw AppException("Дубликат модели ID=" + to_string(m->getId()));
        models.push_back(move(m));
    }

    void addCustomer(Customer c) {
        for (const auto& e : customers)
            if (e.getId() == c.getId())
                throw AppException("Дубликат покупателя ID=" + to_string(c.getId()));
        customers.push_back(move(c));
    }

    Contract& createContract(int customerId, Date sign) {
        findCustomer(customerId);
        int newId = contracts.empty() ? 1 : contracts.back().getId() + 1;
        contracts.emplace_back(newId, customerId, sign);
        return contracts.back();
    }

    void addSaleItem(int contractId, int modelId, int qty) {
        Contract* c = nullptr;
        for (auto& ct : contracts)
            if (ct.getId() == contractId) { c = &ct; break; }
        if (!c) throw AppException("Договор ID=" + to_string(contractId) + " не найден");

        FurnitureModel* m = findModel(modelId);
        c->addItem(SaleItem(modelId, qty, m->getPrice()));
    }

    // Можно было бы хранить сумму договора в отдельном поле и обновлять её при добавлении
    // позиции — тогда выручка считалась бы за O(C) вместо O(C·k). Но такое поле пришлось бы
    // синхронизировать при каждом изменении позиций, а забытая синхронизация даёт тихую ошибку
    // в учёте. При наших объёмах выигрыш не стоит риска, поэтому сумма считается по запросу:
    // один проход по договорам с фильтром по дате и вызовом total().
    double revenue(const Date& from, const Date& to) const {
        double sum = 0;
        for (const auto& c : contracts) {
            if (c.getSignDate() < from || to < c.getSignDate()) continue;
            sum += c.total();
        }
        return sum;
    }

    // Можно было бы взять unordered_map (в среднем O(1), но в худшем случае O(n)) и partial_sort
    // для отбора топ-N (O(M log N)). Я отказалась: нужна предсказуемая сложность, а partial_sort
    // усложняет код ради выигрыша, которого при малых M почти не видно. Поэтому map + sort:
    // группировка O(C·k·log M), сортировка O(M log M).
    vector<pair<string, int>> topModels(int n) const {
        map<int, int> qtyByModel;
        for (const auto& c : contracts)
            for (const auto& it : c.getItems())
                qtyByModel[it.getModelId()] += it.getQuantity();

        vector<pair<int, int>> v(qtyByModel.begin(), qtyByModel.end());
        sort(v.begin(), v.end(),
             [](auto& a, auto& b) { return a.second > b.second; });

        vector<pair<string, int>> res;
        for (size_t i = 0; i < v.size() && (int)i < n; ++i) {
            const auto* m = findModel(v[i].first);
            res.push_back({m->getFullName(), v[i].second});
        }
        return res;
    }

    // Можно было бы взять unordered_set (в среднем O(1)). Отказалась по той же причине,
    // что и в topModels: предпочла детерминированную логарифмическую сложность
    // O(C·k·log S + M·log S).
    vector<string> neverSoldModels() const {
        set<int> sold;
        for (const auto& c : contracts)
            for (const auto& it : c.getItems())
                sold.insert(it.getModelId());

        vector<string> res;
        for (const auto& m : models)
            if (!sold.count(m->getId()))
                res.push_back(m->getFullName());
        return res;
    }

    string contractDetails(int contractId) const {
        for (const auto& c : contracts) {
            if (c.getId() != contractId) continue;
            ostringstream oss;
            oss << "Договор №" << c.getId()
                << " | покупатель: " << findCustomer(c.getCustomerId()).getName()
                << " | подписан: " << c.getSignDate().str() << "\n";
            for (const auto& it : c.getItems()) {
                const auto* m = findModel(it.getModelId());
                oss << "   - " << m->getFullName()
                    << " x" << it.getQuantity()
                    << " = " << fixed << setprecision(2)
                    << it.lineTotal() << " руб.\n";
            }
            oss << "   ИТОГО: " << c.total() << " руб.";
            return oss.str();
        }
        throw AppException("Договор ID=" + to_string(contractId) + " не найден");
    }

    string contractClass(int contractId) const {
        for (const auto& c : contracts)
            if (c.getId() == contractId) return c.classify();
        throw AppException("Договор ID=" + to_string(contractId) + " не найден");
    }
};
