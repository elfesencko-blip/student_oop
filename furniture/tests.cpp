#include "furniture.hpp"

int passed = 0, failed = 0;

void check(bool cond, const string& name) {
    cout << (cond ? "  [PASS] " : "  [FAIL] ") << name << "\n";
    cond ? ++passed : ++failed;
}

template <class F>
void checkThrow(F fn, const string& name) {
    bool caught = false;
    try { fn(); } catch (const AppException&) { caught = true; }
    check(caught, name);
}

int main() {
    cout << "===== ЗАПУСК ТЕСТОВ =====\n";

    FurnitureStore store;

    store.addModel(make_unique<Desk>(1, "Компьютерный стол", "СК-1", 8500));
    store.addModel(make_unique<Desk>(2, "Письменный стол", "П-1", 6200));
    store.addModel(make_unique<Cabinet>(3, "Тумба", "Т-1", 4500));
    store.addModel(make_unique<Cabinet>(4, "Шкаф", "Ш-1", 12500));
    store.addModel(make_unique<Desk>(5, "Стол руководителя", "СР-1", 18000));

    store.addCustomer(Customer(1, "Средняя школа №1"));
    store.addCustomer(Customer(2, "ООО «Вектор»"));
    store.addCustomer(Customer(3, "Техникум №7"));

    store.createContract(1, Date(2024, 1, 15));
    store.addSaleItem(1, 1, 10);
    store.addSaleItem(1, 3, 5);

    store.createContract(2, Date(2024, 2, 10));
    store.addSaleItem(2, 5, 20);
    store.addSaleItem(2, 4, 10);

    store.createContract(3, Date(2024, 3, 5));
    store.addSaleItem(3, 2, 5);

    check(store.revenue(Date(2024, 1, 1), Date(2024, 12, 31)) == 107500 + 485000 + 31000,
          "Выручка за 2024 год");
    check(store.revenue(Date(2024, 2, 1), Date(2024, 2, 28)) == 485000,
          "Выручка за февраль");

    auto top = store.topModels(2);
    check(top.size() == 2 && top[0].first == "Стол руководителя СР-1" && top[0].second == 20,
          "Топ-2: лидер — СР-1 (20 шт.)");
    check(top[1].first == "Компьютерный стол СК-1" && top[1].second == 10,
          "Топ-2: второе место — СК-1 (10 шт.)");

    auto never = store.neverSoldModels();
    check(never.empty(), "Непроданных моделей нет");

    check(store.contractDetails(2).find("485000") != string::npos,
          "Детализация договора 2: итого 485000");

    check(store.contractClass(1) == "Средний", "Договор 1: класс «Средний» (107500)");
    check(store.contractClass(2) == "Средний", "Договор 2: класс «Средний» (485000)");
    check(store.contractClass(3) == "Малый",   "Договор 3: класс «Малый» (31000)");

    checkThrow([&]{ store.addSaleItem(999, 1, 1); }, "Исключение: несуществующий договор");
    checkThrow([&]{ store.addSaleItem(1, 999, 1); }, "Исключение: несуществующая модель");
    checkThrow([&]{ store.addSaleItem(1, 1, 0); }, "Исключение: количество = 0");
    checkThrow([&]{ store.addModel(make_unique<Desk>(1, "X", "Y", 100)); },
               "Исключение: дубликат ID модели");

    cout << "\n===== ИТОГО: " << passed << " PASS, "
         << failed << " FAIL =====\n";
    return failed == 0 ? 0 : 1;
}
