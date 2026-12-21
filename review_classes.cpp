#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <cmath>
#include <stdexcept>

using namespace std;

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

    // Проверка переполнения и учёт потерь оставлены в базе, чтобы наследники
    // не дублировали логику — после ревью PQ переопределяет только onPush.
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
    const map<string, size_t>& getDroppedByClass() const { return droppedByClass; }

protected:
    virtual void onPush(const Packet& p) { buffer.push_back(p); }
};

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

class PriorityQueueDiscipline : public QueueDiscipline {
public:
    PriorityQueueDiscipline(size_t capacity) : QueueDiscipline("PQ", capacity) {}
protected:
    // После ревью переопределяется только хук вставки, без дублирования push.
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

class WfqQueueDiscipline : public QueueDiscipline {
public:
    WfqQueueDiscipline(size_t capacity) : QueueDiscipline("WFQ", capacity) {}
    Packet pop() override {
        if (buffer.empty()) throw runtime_error("pop from empty queue");
        auto best = buffer.begin();
        for (auto it = buffer.begin(); it != buffer.end(); ++it) {
            double sIt   = it->getTrafficClass().getPriority() / it->getTrafficClass().getWeight();
            double sBest = best->getTrafficClass().getPriority() / best->getTrafficClass().getWeight();
            if (sIt > sBest) best = it;
        }
        Packet p = *best;
        buffer.erase(best);
        return p;
    }
};

class RoundRobinQueueDiscipline : public QueueDiscipline {
    int lastPriority;
public:
    RoundRobinQueueDiscipline(size_t capacity)
        : QueueDiscipline("RR", capacity), lastPriority(-1) {}
    Packet pop() override {
        if (buffer.empty()) throw runtime_error("pop from empty queue");
        for (size_t i = 0; i < buffer.size(); ++i) {
            if (buffer[i].getTrafficClass().getPriority() != lastPriority) {
                Packet p = buffer[i];
                buffer.erase(buffer.begin() + i);
                lastPriority = p.getTrafficClass().getPriority();
                return p;
            }
        }
        Packet p = buffer.front();
        buffer.erase(buffer.begin());
        lastPriority = p.getTrafficClass().getPriority();
        return p;
    }
};

class QoSCollector {
protected:
    struct Stats { double sum = 0, sumSq = 0; size_t served = 0, dropped = 0; };
    map<string, Stats> stats;
public:
    // После ревью статистика ведётся по классам: компромисс между политиками
    // виден на уровне классов, а не в среднем по всем пакетам.
    void recordServed(const Packet& p) {
        auto& s = stats[p.getTrafficClass().getName()];
        double d = p.getServiceStart() - p.getArrival();
        s.sum += d; s.sumSq += d * d; ++s.served;
    }
    void recordDropped(const string& name, size_t n = 1) {
        stats[name].dropped += n;
    }
    double averageDelay(const string& name) const {
        auto it = stats.find(name);
        if (it == stats.end() || it->second.served == 0) return 0.0;
        return it->second.sum / it->second.served;
    }
    double jitter(const string& name) const {
        auto it = stats.find(name);
        if (it == stats.end() || it->second.served == 0) return 0.0;
        double m = it->second.sum / it->second.served;
        double v = it->second.sumSq / it->second.served - m * m;
        return v > 0 ? sqrt(v) : 0.0;
    }
    double lossRatio(const string& name) const {
        auto it = stats.find(name);
        if (it == stats.end()) return 0.0;
        size_t total = it->second.served + it->second.dropped;
        return total > 0 ? double(it->second.dropped) / total : 0.0;
    }
    // Индекс Джайни добавлен после ревью: мера равномерности обслуживания классов.
    double jainIndex() const {
        if (stats.empty()) return 0.0;
        double sum = 0, sumSq = 0;
        for (const auto& kv : stats) { sum += kv.second.served; sumSq += double(kv.second.served) * kv.second.served; }
        return sumSq > 0 ? sum * sum / (stats.size() * sumSq) : 0.0;
    }
};

class TrafficGenerator {
protected:
    double intensity;
    vector<const TrafficClass*> classes;
public:
    TrafficGenerator(double intensity) : intensity(intensity) {
        if (intensity <= 0) throw invalid_argument("intensity must be positive");
    }
    void addClass(const TrafficClass& c) { classes.push_back(&c); }
    // После ревью нагрузка вынесена в параметр сценария: генератор отделён
    // от дисциплин и варьируется независимо от политики.
    vector<Packet> generate(double duration) const {
        vector<Packet> packets;
        if (classes.empty()) return packets;
        int id = 0; double t = 0, step = 1.0 / intensity;
        while (t < duration) {
            const TrafficClass& c = *classes[id % classes.size()];
            packets.emplace_back(++id, c, t);
            t += step;
        }
        return packets;
    }
};

class Scheduler {
protected:
    // После ревью очереди хранятся по имени класса — схема «одна дисциплина
    // на класс» доведена до конца; владение через unique_ptr.
    map<string, unique_ptr<QueueDiscipline>> queues;
    QoSCollector& collector;
    double serviceTime, currentTime;
public:
    Scheduler(double serviceTime, QoSCollector& collector)
        : collector(collector), serviceTime(serviceTime), currentTime(0.0) {
        if (serviceTime <= 0) throw invalid_argument("serviceTime must be positive");
    }
    void addQueue(const string& name, unique_ptr<QueueDiscipline> q) {
        queues[name] = move(q);
    }
    void push(const Packet& p) {
        auto it = queues.find(p.getTrafficClass().getName());
        if (it != queues.end()) it->second->push(p);
    }
    // После ревью serviceStart проставляется последовательно: время растёт
    // по мере обслуживания, поэтому задержка зависит от порядка.
    void run() {
        bool any = true;
        while (any) {
            any = false;
            for (auto& kv : queues) {
                auto& q = kv.second;
                if (!q->empty()) {
                    Packet p = q->pop();
                    p.setServiceStart(currentTime);
                    collector.recordServed(p);
                    currentTime += serviceTime;
                    any = true;
                }
            }
        }
        // После ревью потери учитываются по классам, а не общим счётчиком.
        for (auto& kv : queues)
            for (const auto& d : kv.second->getDroppedByClass())
                collector.recordDropped(d.first, d.second);
    }
};

class Simulation {
    TrafficClass voice, video, data;
public:
    Simulation() : voice("voice", 2), video("video", 1), data("data", 0) {}

    // После ревью сценарий вынесен в отдельный класс: один набор пакетов
    // прогоняется через дисциплину, метрики выводятся по классам.
    void runOne(const string& name, double serviceTime, double intensity,
                double duration, size_t capacity) {
        QoSCollector col;
        TrafficGenerator gen(intensity);
        gen.addClass(voice); gen.addClass(video); gen.addClass(data);
        auto packets = gen.generate(duration);

        Scheduler sch(serviceTime, col);
        sch.addQueue("voice", make(name, capacity));
        sch.addQueue("video", make(name, capacity));
        sch.addQueue("data",  make(name, capacity));
        for (const auto& p : packets) sch.push(p);
        sch.run();

        cout << name
             << " voice: avg=" << col.averageDelay("voice")
             << " jit=" << col.jitter("voice")
             << " loss=" << col.lossRatio("voice")
             << " | video: avg=" << col.averageDelay("video")
             << " | data: avg=" << col.averageDelay("data")
             << " | Jain=" << col.jainIndex() << "\n";
    }

private:
    unique_ptr<QueueDiscipline> make(const string& name, size_t cap) {
        if (name == "FIFO") return make_unique<FifoQueueDiscipline>(cap);
        if (name == "PQ")   return make_unique<PriorityQueueDiscipline>(cap);
        if (name == "WFQ")  return make_unique<WfqQueueDiscipline>(cap);
        if (name == "RR")   return make_unique<RoundRobinQueueDiscipline>(cap);
        throw invalid_argument("unknown discipline: " + name);
    }
};

int main() {
    Simulation sim;
    for (const string& name : {"FIFO", "PQ", "WFQ", "RR"})
        sim.runOne(name, 0.1, 10.0, 1.0, 5);
}
