#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>

using namespace std;

// Базовые классы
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
};

class Packet {
protected:
    int id;
    const TrafficClass* cls;
    double arrival;
    double serviceStart;   // время начала обслуживания; <0 — ещё не обслужен
public:
    Packet(int id, const TrafficClass& cls, double arrival)
        : id(id), cls(&cls), arrival(arrival), serviceStart(-1.0) {
        if (arrival < 0) throw invalid_argument("arrival must be non-negative");
    }
    int getId() const { return id; }
    const TrafficClass& getTrafficClass() const { return *cls; }
    double getArrival() const { return arrival; }
    double getServiceStart() const { return serviceStart; }
    void setServiceStart(double t) { serviceStart = t; }   // проставляет дисциплина
};

// Абстрактная дисциплина очереди
class QueueDiscipline {
protected:
    string name;
    vector<Packet> buffer;
    size_t capacity;
    size_t dropped;
public:
    QueueDiscipline(const string& name, size_t capacity)
        : name(name), capacity(capacity), dropped(0) {
        if (capacity == 0) throw invalid_argument("capacity must be positive");
    }
    virtual ~QueueDiscipline() = default;

    // Общая логика постановки: проверка переполнения + учёт потерь
    virtual void push(const Packet& p) {
        if (buffer.size() >= capacity) { ++dropped; return; }
        buffer.push_back(p);
    }
    // Правило извлечения задаёт наследник
    virtual Packet pop() = 0;

    string getName() const { return name; }
    size_t getSize() const { return buffer.size(); }
    size_t getDropped() const { return dropped; }
    bool empty() const { return buffer.empty(); }
};

// FIFO 
class FifoQueueDiscipline : public QueueDiscipline {
public:
    FifoQueueDiscipline(size_t capacity) : QueueDiscipline("FIFO", capacity) {}
    Packet pop() override {
        if (buffer.empty()) throw runtime_error("pop from empty queue");
        Packet p = buffer.front();
        buffer.erase(buffer.begin());
        return p;
    }
};

// Приоритетная (PQ)
class PriorityQueueDiscipline : public QueueDiscipline {
public:
    PriorityQueueDiscipline(size_t capacity) : QueueDiscipline("PQ", capacity) {}
    void push(const Packet& p) override {
        if (buffer.size() >= capacity) { ++dropped; return; }
        auto it = buffer.begin();
        while (it != buffer.end() &&
               it->getTrafficClass().getPriority() >= p.getTrafficClass().getPriority())
            ++it;
        buffer.insert(it, p);
    }
    Packet pop() override {
        if (buffer.empty()) throw runtime_error("pop from empty queue");
        Packet p = buffer.front();
        buffer.erase(buffer.begin());
        return p;
    }
};

// Демонстрация полиморфизма
// Один и тот же код работает с любой дисциплиной через базовый интерфейс
void run(QueueDiscipline& q, double serviceStart) {
    while (!q.empty()) {
        Packet p = q.pop();
        p.setServiceStart(serviceStart);           // дисциплина проставляет время
        cout << q.getName() << ": id=" << p.getId()
             << " class=" << p.getTrafficClass().getName()
             << " prio=" << p.getTrafficClass().getPriority()
             << " delay=" << (serviceStart - p.getArrival()) << "\n";
    }
    cout << q.getName() << " dropped=" << q.getDropped() << "\n";
}

int main() {
    TrafficClass voice("voice", 2);
    TrafficClass data ("data",  1);

    Packet p1(1, data,  0.0);
    Packet p2(2, voice, 0.1);
    Packet p3(3, data,  0.2);

    FifoQueueDiscipline fifo(3);
    PriorityQueueDiscipline pq(3);
    for (auto* q : {static_cast<QueueDiscipline*>(&fifo),
                    static_cast<QueueDiscipline*>(&pq)}) {
        q->push(p1); q->push(p2); q->push(p3);
    }

    run(fifo, 1.0);
    run(pq,   1.0);
}
