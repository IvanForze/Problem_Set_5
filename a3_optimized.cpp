#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <cmath>
#include <set>
#include <algorithm>
#include <fstream>
#include <cstdint>

class RandomStreamGen {
private:
    std::mt19937 rng;
    std::uniform_int_distribution<int> len_dist;
    std::uniform_int_distribution<int> char_dist;
    const std::string chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";

public:
    RandomStreamGen(unsigned int seed = 42) : rng(seed), len_dist(5, 30), char_dist(0, 62) {}

    std::string next() {
        int length = len_dist(rng);
        std::string s;
        s.reserve(length);
        for (int i = 0; i < length; ++i) {
            s += chars[char_dist(rng)];
        }
        return s;
    }

    std::vector<std::string> generate_batch(size_t size) {
        std::vector<std::string> batch;
        batch.reserve(size);
        for (size_t i = 0; i < size; ++i) {
            batch.push_back(next());
        }
        return batch;
    }
};

class HashFuncGen64 {
public:
    static uint64_t hash(const std::string& key) {
        uint64_t hash = 0xcbf29ce484222325;
        for (char c : key) {
            hash ^= (uint8_t)c;
            hash *= 0x100000001b3;
        }
        return hash;
    }
};

class CompactStorage {
    std::vector<uint8_t> bytes;
public:
    CompactStorage(int m) {
        bytes.resize((m * 6 + 7) / 8, 0);
    }

    uint8_t get(int i) {
        size_t bit_pos = i * 6;
        size_t byte_pos = bit_pos / 8;
        size_t bit_offset = bit_pos % 8;
        
        uint16_t two_bytes = bytes[byte_pos];
        if (byte_pos + 1 < bytes.size()) {
            two_bytes |= (uint16_t(bytes[byte_pos + 1]) << 8);
        }
        
        return (two_bytes >> bit_offset) & 0x3F;
    }

    void set(int i, uint8_t val) {
        if (val > 63) val = 63;
        size_t bit_pos = i * 6;
        size_t byte_pos = bit_pos / 8;
        size_t bit_offset = bit_pos % 8;

        uint16_t two_bytes = bytes[byte_pos];
        if (byte_pos + 1 < bytes.size()) {
            two_bytes |= (uint16_t(bytes[byte_pos + 1]) << 8);
        }

        uint16_t mask = 0x3F << bit_offset;
        two_bytes &= ~mask;
        two_bytes |= (uint16_t(val) << bit_offset);

        bytes[byte_pos] = two_bytes & 0xFF;
        if (byte_pos + 1 < bytes.size()) {
            bytes[byte_pos + 1] = (two_bytes >> 8) & 0xFF;
        }
    }
    
    size_t size_in_bytes() const {
        return bytes.size();
    }
};

class HyperLogLogOptimized {
private:
    int b;
    int m;
    double alphaMM;
    CompactStorage registers;

    uint8_t get_rho(uint64_t w) {
        if (w == 0) return 64 - b + 1;
        uint8_t rho = 1;
        while ((w & 1) == 0) {
            w >>= 1;
            rho++;
        }
        return rho;
    }

public:
    HyperLogLogOptimized(int b_val = 12) : b(b_val), m(1 << b_val), registers(1 << b_val) {
        double alpha;
        switch (m) {
            case 16: alpha = 0.673; break;
            case 32: alpha = 0.697; break;
            case 64: alpha = 0.709; break;
            default: alpha = 0.7213 / (1.0 + 1.079 / m);
        }
        alphaMM = alpha * m * m;
    }

    void add(const std::string& item) {
        uint64_t x = HashFuncGen64::hash(item);
        uint64_t j = x >> (64 - b);
        uint64_t w = x & ((1ULL << (64 - b)) - 1);
        
        uint8_t rho = get_rho(w);
        uint8_t current_val = registers.get(j);
        if (rho > current_val) {
            registers.set(j, rho);
        }
    }

    double count() {
        double sum_inv = 0.0;
        for (int i = 0; i < m; ++i) {
            sum_inv += std::pow(2.0, -registers.get(i));
        }
        double E = alphaMM / sum_inv;

        if (E <= 2.5 * m) {
            int V = 0;
            for (int i = 0; i < m; ++i) {
                if (registers.get(i) == 0) V++;
            }
            if (V > 0) E = m * std::log((double)m / V);
        }
        
        return E;
    }
    
    size_t memory_usage() {
        return registers.size_in_bytes();
    }
};

int main() {
    const int NUM_STREAMS = 5;
    const int STREAM_SIZE = 50000;
    const int STEPS = 20;
    const int B_VAL = 12;

    std::ofstream fout("hll_optimized_data.csv");
    fout << "RunID,Step,Exact,Estimated" << std::endl;

    HyperLogLogOptimized temp_hll(B_VAL);
    std::cout << "Memory Usage for b=" << B_VAL << ": " << temp_hll.memory_usage() << " bytes." << std::endl;
    std::cout << "Standard Usage would be: " << (1 << B_VAL) << " bytes." << std::endl;
    std::cout << "Savings: " << (1.0 - (double)temp_hll.memory_usage() / (1 << B_VAL)) * 100 << "%" << std::endl;

    for (int run = 0; run < NUM_STREAMS; ++run) {
        HyperLogLogOptimized hll(B_VAL);
        std::set<std::string> exact_set;
        RandomStreamGen gen(1337 + run); 

        int step_size = STREAM_SIZE / STEPS;
        
        for (int step = 1; step <= STEPS; ++step) {
            auto batch = gen.generate_batch(step_size);
            for (const auto& s : batch) {
                hll.add(s);
                exact_set.insert(s);
            }
            fout << run << "," << step * step_size << "," << exact_set.size() << "," << hll.count() << std::endl;
        }
        std::cout << "Run " << run + 1 << " completed." << std::endl;
    }
    fout.close();
    std::cout << "Data saved to hll_optimized_data.csv" << std::endl;
    return 0;
}
