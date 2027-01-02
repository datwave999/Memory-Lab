#include "Pipeline.h"
#include "TestRunner.h"

#include <atomic>
#include <cstdint>
#include <exception>
#include <iostream>

namespace {

bool FullRun() {
    PipelineConfig config;
    config.batchCount = 4;
    config.messagesPerBatch = 1000;
    config.queueSlots = 64; // Smaller than a batch, so the indices wrap around
    ConsumerStats stats;

    if (!RunPipeline(config, stats)) {
        std::cerr << "  Pipeline run failed\n";
        return false;
    }

    // Values are 1 to 4000, so the sum is 4000 * 4001 / 2
    const std::uint64_t expectedMessages = 4000;
    const std::uint64_t expectedChecksum = 8002000;

    if (stats.messagesProcessed != expectedMessages) {
        std::cerr << "  Incorrect message count: " << stats.messagesProcessed << '\n';
        return false;
    }
    if (stats.checksum != expectedChecksum) {
        std::cerr << "  Incorrect checksum: " << stats.checksum << '\n';
        return false;
    }
    return true;
}

bool WrongSequence() {
    SPSCQueue<PacketMetadata> queue(4);
    PacketMetadata packet{0, 1, 0, 0};
    ConsumerStats stats;
    std::atomic<bool> stopRequested{false};

    // Push before consuming, otherwise ConsumeBatch would wait forever
    if (!queue.Push(&packet)) {
        std::cerr << "  Push failed on an empty queue\n";
        return false;
    }

    // The packet has sequence 0, but the consumer expects 5
    if (ConsumeBatch(queue, 5, 1, stats, stopRequested)) {
        std::cerr << "  Wrong sequence was accepted\n";
        return false;
    }
    if (!stopRequested.load(std::memory_order_relaxed)) {
        std::cerr << "  Wrong sequence did not request a stop\n";
        return false;
    }
    if (stats.messagesProcessed != 0 || stats.checksum != 0) {
        std::cerr << "  Rejected packet was still counted\n";
        return false;
    }
    return true;
}

}

int RunPipelineTests() {
    struct Test {
        const char* name;
        bool (*run)();
    };

    const Test tests[] = {
        {"Full run", FullRun},
        {"Wrong sequence", WrongSequence},
    };

    std::cout << "\n==== Pipeline Tests ====\n";

    int failures = 0;
    for (const auto& test : tests) {
        std::cout << "Running " << test.name << "...\n";
        try {
            if (test.run()) {
                std::cout << "[PASS] " << test.name << '\n';
            }
            else {
                std::cout << "[FAIL] " << test.name << '\n';
                ++failures;
            }
        }
        catch (const std::exception& error) {
            std::cerr << "[FAIL] " << test.name << ": " << error.what() << '\n';
            ++failures;
        }
    }
    std::cout << "Pipeline tests: " << failures << " failed\n";
    return failures;
}
