#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <cmath>
#include <set>
#include <algorithm>
#include <functional>
#include <fstream>
 
class RandomStreamGen {
private:
    std::mt19937 rng;
    std::uniform_int_distribution<int> len_dist;
    std::uniform_int_distribution<int> char_dist;
    const std::string chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";

public:
    RandomStreamGen(unsigned int seed = 42) 
        : rng(seed), len_dist(5, 30), char_dist(0, 62) {}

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


class HashFuncGen {
public:
    static uint32_t hash(const std::string& key, uint32_t seed = 0) {
        const uint32_t c1 = 0xcc9e2d51;
        const uint32_t c2 = 0x1b873593;
        const int r1 = 15;
        const int r2 = 13;
        const uint32_t m = 5;
        const uint32_t n = 0xe6546b64;

        uint32_t hash = seed;
        const int len = key.length();
        const uint8_t* data = (const uint8_t*)key.data();
        const int nblocks = len / 4;

        const uint32_t* blocks = (const uint32_t*)(data);
        
        for (int i = 0; i < nblocks; i++) {
            uint32_t k = blocks[i];
            k *= c1;
            k = (k << r1) | (k >> (32 - r1));
            k *= c2;

            hash ^= k;
            hash = (hash << r2) | (hash >> (32 - r2));
            hash = hash * m + n;
        }

        const uint8_t* tail = (const uint8_t*)(data + nblocks * 4);
        uint32_t k1 = 0;

        switch (len & 3) {
        case 3: k1 ^= tail[2] << 16;
        case 2: k1 ^= tail[1] << 8;
        case 1: k1 ^= tail[0];
                k1 *= c1; k1 = (k1 << r1) | (k1 >> (32 - r1)); k1 *= c2; hash ^= k1;
        }

        hash ^= len;
        hash ^= (hash >> 16);
        hash *= 0x85ebca6b;
        hash ^= (hash >> 13);
        hash *= 0xc2b2ae35;
        hash ^= (hash >> 16);

        return hash;
    }
};

class HyperLogLog {
private:
    int b;
    int m;
    double alphaMM;
    std::vector<uint8_t> registers;

    uint8_t get_rho(uint32_t w) {
        if (w == 0) return 32 - b + 1;
        uint8_t rho = 1;
        while ((w & 1) == 0) {
            w >>= 1;
            rho++;
        }
        return rho;
    }

public:
    HyperLogLog(int b_val = 12) : b(b_val) {
        m = 1 << b;
        registers.resize(m, 0);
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
        uint32_t x = HashFuncGen::hash(item);
        
        uint32_t j = x >> (32 - b);
        
        uint32_t w = x & ((1 << (32 - b)) - 1);
        
        uint8_t rho = get_rho(w);
        if (rho > registers[j]) {
            registers[j] = rho;
        }
    }

    double count() {
        double sum_inv = 0.0;
        for (int val : registers) {
            sum_inv += std::pow(2.0, -val);
        }
        
        double E = alphaMM / sum_inv;

        if (E <= 2.5 * m) {
            int V = 0;
            for (int val : registers) {
                if (val == 0) V++;
            }
            if (V > 0) {
                E = m * std::log((double)m / V);
            }
        }
        else if (E > (1.0/30.0) * 4294967296.0) {
            E = -4294967296.0 * std::log(1.0 - E / 4294967296.0);
        }

        return E;
    }
};

int main() {
    const int NUM_STREAMS = 5;
    const int STREAM_SIZE = 50000;
    const int STEPS = 20;
    const int B_VAL = 12;

    std::ofstream fout("hll_data.csv");
    fout << "RunID,Step,Exact,Estimated" << std::endl;

    std::cout << "Starting simulation..." << std::endl;

    for (int run = 0; run < NUM_STREAMS; ++run) {
        HyperLogLog hll(B_VAL);
        std::set<std::string> exact_set;
        RandomStreamGen gen(42 + run); 

        int step_size = STREAM_SIZE / STEPS;
        
        for (int step = 1; step <= STEPS; ++step) {
            auto batch = gen.generate_batch(step_size);
            
            for (const auto& s : batch) {
                hll.add(s);
                exact_set.insert(s);
            }

            fout << run << "," 
                 << step * step_size << "," 
                 << exact_set.size() << "," 
                 << hll.count() << std::endl;
        }
        std::cout << "Run " << run + 1 << " completed." << std::endl;
    }

    fout.close();
    std::cout << "Data saved to hll_data.csv" << std::endl;
    return 0;
}