#include "furniture.hpp"

int main() {
    try {
        FurnitureStore store;

        store.addModel(make_unique<Desk>(1, "Компьютерный стол", "СК-1", 8500));
        store.addModel(make_unique<Desk>(2, "Письменный стол", "П-1", 6200));
        store.addModel(make_unique<Cabinet>(3, "Тумба", "Т-1", 4500));

        store.addCustomer(Customer(1, "Средняя школа №1"));
        store.addCustomer(Customer(2, "ООО «Вектор»"));

        store.createContract(1, Date(2024, 1, 15));
        store.addSaleItem(1, 1, 10);
        store.addSaleItem(1, 3, 5);

        store.createContract(2, Date(2024, 2, 10));
        store.addSaleItem(2, 2, 20);

        cout << "Выручка за 2024: "
             << store.revenue(Date(2024, 1, 1), Date(2024, 12, 31)) << " руб.\n";

        cout << "\nТоп-3 моделей:\n";
        int pos = 1;
        for (auto& [name, qty] : store.topModels(3))
            cout << pos++ << ". " << name << " — " << qty << " шт.\n";

        cout << "\nНепроданные модели:\n";
        auto ns = store.neverSoldModels();
        if (ns.empty()) cout << "  (нет)\n";
        else for (auto& s : ns) cout << "  - " << s << "\n";

        cout << "\n" << store.contractDetails(2) << "\n";
        cout << "Класс договора №2: " << store.contractClass(2) << "\n";
        return 0;
    } catch (const exception& e) {
        cerr << "Критическая ошибка: " << e.what() << "\n";
        return 1;
    }
}
