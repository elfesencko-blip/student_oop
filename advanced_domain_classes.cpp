#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <cmath>
#include <stdexcept>

using namespace std;

// Класс обслуживания: категория трафика с именем, приоритетом и весом.
// Вес добавлен, потому что он предусмотрен предметной областью и понадобится
// для взвешенных дисциплин; значение по умолчанию сохраняет совместимость.
class TrafficClass {
protected:
    string name;
    int priority;
    double weight;
public:
    TrafficClass(const string& name, int priority, double weight = 1.0)
        : name(name), priority(priority), weight(weight) {
        if (priority < 0) throw invalid_argument("priority must be non-negative");
        if (weight <= 0) throw invalid_argument("weight must be positive");
    }
    string getName() const { return name; }
    int getPriority() const { return priority; }
    double getWeight() const { return weight; }
    virtual ~TrafficClass() = default;
};

// Пакет: единица данных, ассоциированная с классом обслуживания.
// Указатель на класс без владения выбран потому, что класс общий
// и живёт дольше пакета. serviceStart добавлен для расчёта задержки.
class Packet {
protected:
    int id;
    const TrafficClass* cls;
    double arrival;
    double serviceStart;
public:
    Packet(int id, const TrafficClass& cls, double arrival)
        : id(id), cls(&cls), arrival(arrival), serviceStart(-1.0) {
        if (arrival < 0) throw invalid_argument("arrival must be non-negative");
    }
    int getId() const { return id; }
    const TrafficClass& getTrafficClass() const { return *cls; }
    double getArrival() const { return arrival; }
    double getServiceStart() const { return serviceStart; }
    void setServiceStart(double t) { serviceStart = t; }
};

// Абстрактная дисциплина очереди: хранит буфер, ёмкость и потери по классам.
// Проверка переполнения и учёт потерь оставлены в базе, чтобы наследники
// не дублировали эту логику; наследнику оставлен только хук вставки onPush.
class QueueDiscipline {
protected:
    string name;
    vector<Packet> buffer;
    size_t capacity;
    map<string, size_t> droppedByClass;
public:
    QueueDiscipline(const string& name, size_t capacity)
        : name(name), capacity(capacity) {
        if (capacity == 0) throw invalid_argument("capacity must be positive");
    }
    virtual ~QueueDiscipline() = default;

    virtual void push(const Packet& p) {
        if (buffer.size() >= capacity) {
            ++droppedByClass[p.getTrafficClass().getName()];
            return;
        }
        onPush(p);
    }

    virtual Packet pop() = 0;

    string getName() const { return name; }
    size_t getSize() const { return buffer.size(); }
    bool empty() const { return buffer.empty(); }
    size_t getDropped(const string& className) const {
        auto it = droppedByClass.find(className);
        return it == droppedByClass.end() ? 0 : it->second;
    }
    const map<string, size_t>& getDroppedByClass() const { return droppedByClass; }

protected:
    virtual void onPush(const Packet& p) { buffer.push_back(p); }
};

// FIFO: извлекает пакет, пришедший первым. Наследует базовую вставку
// и переопределяет только правило извлечения.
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

// PQ: извлекает пакет высшего приоритета. Переопределяет только хук вставки,
// чтобы буфер оставался упорядоченным; проверка переполнения остаётся в базе.
class PriorityQueueDiscipline : public QueueDiscipline {
public:
    PriorityQueueDiscipline(size_t capacity) : QueueDiscipline("PQ", capacity) {}
protected:
    void onPush(const Packet& p) override {
        auto it = buffer.begin();
        while (it != buffer.end() &&
               it->getTrafficClass().getPriority() >= p.getTrafficClass().getPriority())
            ++it;
        buffer.insert(it, p);
    }
public:
    Packet pop() override {
        if (buffer.empty()) throw runtime_error("pop from empty queue");
        Packet p = buffer.front();
        buffer.erase(buffer.begin());
        return p;
    }
};

// Сборщик метрик QoS: накапливает статистику по классам и считает среднюю
// задержку, джиттер и долю потерь. Метрики группируются по классам, потому что
// компромисс между политиками проявляется именно на уровне классов, а не
// в среднем по всем пакетам. Джиттер считается как стандартное отклонение
// задержек — формула в предметной области не зафиксирована, принято
// стандартное определение.
class QoSCollector {
protected:
    struct ClassStats {
        double sumDelay = 0.0;
        double sumSqDelay = 0.0;
        size_t served = 0;
        size_t dropped = 0;
    };
    map<string, ClassStats> stats;
public:
    void recordServed(const Packet& p) {
        auto& s = stats[p.getTrafficClass().getName()];
        double d = p.getServiceStart() - p.getArrival();
        s.sumDelay += d;
        s.sumSqDelay += d * d;
        ++s.served;
    }
    void recordDropped(const string& className, size_t count = 1) {
        stats[className].dropped += count;
    }
    double averageDelay(const string& className) const {
        auto it = stats.find(className);
        if (it == stats.end() || it->second.served == 0) return 0.0;
        return it->second.sumDelay / it->second.served;
    }
    double jitter(const string& className) const {
        auto it = stats.find(className);
        if (it == stats.end() || it->second.served == 0) return 0.0;
        double mean = it->second.sumDelay / it->second.served;
        double variance = it->second.sumSqDelay / it->second.served - mean * mean;
        return variance > 0 ? sqrt(variance) : 0.0;
    }
    double lossRatio(const string& className) const {
        auto it = stats.find(className);
        if (it == stats.end()) return 0.0;
        size_t total = it->second.served + it->second.dropped;
        return total > 0 ? double(it->second.dropped) / total : 0.0;
    }
};

// Генератор трафика: формирует поток пакетов с заданной интенсивностью
// и распределением по классам. Отделён от дисциплин, потому что нагрузка —
// параметр сценария, а не свойство очереди, и должна варьироваться независимо.
class TrafficGenerator {
protected:
    double intensity;
    vector<const TrafficClass*> classes;
public:
    TrafficGenerator(double intensity) : intensity(intensity) {
        if (intensity <= 0) throw invalid_argument("intensity must be positive");
    }
    void addClass(const TrafficClass& c) { classes.push_back(&c); }
    vector<Packet> generate(double duration) const {
        vector<Packet> packets;
        if (classes.empty()) return packets;
        int id = 0;
        double t = 0.0;
        double step = 1.0 / intensity;
        while (t < duration) {
            const TrafficClass& c = *classes[id % classes.size()];
            packets.emplace_back(++id, c, t);
            t += step;
        }
        return packets;
    }
};

// Планировщик: обслуживает набор дисциплин, проставляет последовательное
// время начала обслуживания и передаёт события в сборщик метрик.
// Дисциплинами владеет через unique_ptr — планировщик отвечает за их время
// жизни и работает через базовый интерфейс; удаление корректно за счёт
// виртуального деструктора. Время начала обслуживания растёт по мере
// обслуживания (t, t + d, t + 2d): пакет, обслуженный раньше, получает
// меньшую задержку, поэтому сравнение политик становится содержательным.
class Scheduler {
protected:
    vector<unique_ptr<QueueDiscipline>> queues;
    QoSCollector& collector;
    double serviceTime;
    double currentTime;
public:
    Scheduler(double serviceTime, QoSCollector& collector)
        : collector(collector), serviceTime(serviceTime), currentTime(0.0) {
        if (serviceTime <= 0) throw invalid_argument("serviceTime must be positive");
    }
    void addQueue(unique_ptr<QueueDiscipline> q) {
        queues.push_back(move(q));
    }
    void push(const Packet& p) {
        if (!queues.empty()) queues.front()->push(p);
    }
    void run() {
        bool any = true;
        while (any) {
            any = false;
            for (auto& q : queues) {
                if (!q->empty()) {
                    Packet p = q->pop();
                    p.setServiceStart(currentTime);
                    collector.recordServed(p);
                    currentTime += serviceTime;
                    any = true;
                }
            }
        }
        for (auto& q : queues) {
            for (const auto& kv : q->getDroppedByClass())
                collector.recordDropped(kv.first, kv.second);
        }
    }
    double getCurrentTime() const { return currentTime; }
};

int main() {
    TrafficClass voice("voice", 2, 1.0);
    TrafficClass data ("data",  1, 1.0);

    QoSCollector collector;

    TrafficGenerator gen(10.0);
    gen.addClass(voice);
    gen.addClass(data);
    auto packets = gen.generate(1.0);

    Scheduler scheduler(0.1, collector);
    scheduler.addQueue(make_unique<FifoQueueDiscipline>(5));
    scheduler.addQueue(make_unique<PriorityQueueDiscipline>(5));

    for (const auto& p : packets) scheduler.push(p);
    scheduler.run();

    cout << "FIFO: avg voice=" << collector.averageDelay("voice")
         << " jitter=" << collector.jitter("voice")
         << " loss=" << collector.lossRatio("voice") << "\n";
    cout << "PQ:   avg data=" << collector.averageDelay("data")
         << " jitter=" << collector.jitter("data")
         << " loss=" << collector.lossRatio("data") << "\n";
}
```
