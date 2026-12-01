#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>

using namespace std;

// ==================== Базовые классы (этап 0) ====================
class TrafficClass {
protected:
    string name;
    int priority;
public:
    TrafficClass(const string& name, int priority) : name(name), priority(priority) {
        if (priority < 0) throw invalid_argument("priority must be non-negative");
    }
    string getName() const { return name; }
    int getPriority() const { return priority; }
    virtual ~TrafficClass() = default;
};

class Packet {
protected:
    int id;
    const TrafficClass* cls;
    double arrival;
public:
    Packet(int id, const TrafficClass& cls, double arrival)
        : id(id), cls(&cls), arrival(arrival) {
        if (arrival < 0) throw invalid_argument("arrival must be non-negative");
    }
    int getId() const { return id; }
    const TrafficClass& getTrafficClass() const { return *cls; }
    double getArrival() const { return arrival; }
};

// ==================== Дисциплина очереди ====================
// Абстракция политики обслуживания: хранение отделено от правила извлечения
class QueueDiscipline {
protected:
    string name;
    vector<Packet> buffer;      // общий буфер для всех политик
    size_t capacity;            // ёмкость; при переполнении — потеря
public:
    QueueDiscipline(const string& name, size_t capacity)
        : name(name), capacity(capacity) {
        if (capacity == 0) throw invalid_argument("capacity must be positive");
    }
    virtual ~QueueDiscipline() = default;

    virtual void push(const Packet& p) {
        if (buffer.size() >= capacity) return;   // переполнение — пакет теряется
        buffer.push_back(p);
    }
    virtual Packet pop() = 0;                    // правило извлечения задаёт наследник

    string getName() const { return name; }
    size_t getSize() const { return buffer.size(); }
    bool empty() const { return buffer.empty(); }
};

// Приоритетная дисциплина (PQ): первым извлекается пакет высшего приоритета
class PriorityQueueDiscipline : public QueueDiscipline {
public:
    PriorityQueueDiscipline(size_t capacity)
        : QueueDiscipline("PQ", capacity) {}

    // Держим буфер упорядоченным по убыванию приоритета при вставке
    void push(const Packet& p) override {
        if (buffer.size() >= capacity) return;
        auto it = buffer.begin();
        while (it != buffer.end() &&
               it->getTrafficClass().getPriority() >= p.getTrafficClass().getPriority())
            ++it;
        buffer.insert(it, p);
    }

    // front() — самый приоритетный пакет
    Packet pop() override {
        if (buffer.empty()) throw runtime_error("pop from empty queue");
        Packet p = buffer.front();
        buffer.erase(buffer.begin());
        return p;
    }
};

// ==================== Демонстрация ====================
int main() {
    TrafficClass voice("voice", 2);
    TrafficClass video("video", 1);
    TrafficClass data ("data",  0);

    PriorityQueueDiscipline pq(3);
    pq.push(Packet(1, data,  0.0));
    pq.push(Packet(2, voice, 0.1));
    pq.push(Packet(3, video, 0.2));
    pq.push(Packet(4, data,  0.3));   // переполнение — потеря

    // Порядок извлечения: voice -> video -> data
    while (!pq.empty()) {
        Packet p = pq.pop();
        cout << p.getId() << " " << p.getTrafficClass().getName() << "\n";
    }
}
