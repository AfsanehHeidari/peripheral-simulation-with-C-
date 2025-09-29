
// compile: g++ -std=c++17 -O2 sim_peripheral.cpp -pthread -o sim_peripheral && ./sim_peripheral
#include <iostream>
#include <thread>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>

class SimPeripheral {
public:
    enum { CTRL=0, STATUS=1, DATA=2, CMD=3, NREGS=4 };
    SimPeripheral() : running(true), pending(false) {
        for (int i=0;i<NREGS;i++) regs[i].store(0);
        worker = std::thread(&SimPeripheral::process, this);
    }
    ~SimPeripheral() {
        {
            std::lock_guard<std::mutex> lk(m);
            running = false;
            pending = true;
        }
        cv.notify_one();
        if (worker.joinable()) worker.join();
    }

    void write(int r, uint32_t v) {
        regs[r].store(v);
        if (r == CMD) {
            {
                std::lock_guard<std::mutex> lk(m);
                pending = true;
            }
            cv.notify_one();
        }
    }

    uint32_t read(int r) {
        return regs[r].load();
    }

private:
    std::atomic<uint32_t> regs[NREGS];
    std::thread worker;
    std::mutex m;
    std::condition_variable cv;
    bool running;
    bool pending;

    void process() {
        std::unique_lock<std::mutex> lk(m);
        while (running) {
            cv.wait(lk, [&]{ return pending || !running; });
            if (!running) break;
            pending = false;
            lk.unlock();
            /* simulate action */
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
            regs[STATUS].store(1);            // signal done
            regs[CTRL].fetch_add(1);         // increment ctrl as example side-effect
            lk.lock();
        }
    }
};

int main() {
    SimPeripheral p;
    std::cout << "Issuing command...\n";
    p.write(SimPeripheral::CMD, 0x1);
    /* poll */
    while (p.read(SimPeripheral::STATUS) == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::cout << "STATUS = " << p.read(SimPeripheral::STATUS) << "\n";
    std::cout << "CTRL  = " << p.read(SimPeripheral::CTRL) << "\n";
    return 0;
}