# Pipeline Benchmarks

## Workload and Timing

Both pipelines use one producer and one consumer to process 128 batches of 65,536 packets: **8,388,608 messages** in total. They generate the same 32-byte `PacketMetadata` objects, check the same sequence numbers, and accumulate the same checksum. Both queues have a maximum of 4,095 queued pointers.

- **Arena + SPSC:** Allocate packets from a pre-faulted 2 MiB arena, transfer their pointers through the SPSC queue, and reset the arena after each batch is acknowledged.
- **Basic pipeline:** Allocate each packet with `new`, transfer its pointer through a mutex-protected `std::queue`, and call `delete` after processing. It uses the same batch acknowledgement and `_mm_pause()` retry policy.

The custom implementation is measured by `RunTimedPipeline()` in `benchmarks/benchmark_pipeline.cpp`. The basic implementation is measured by `RunTimedBaselinePipeline()` in `benchmarks/BasicPipeline.h`.

1. Create the resources and both worker threads before timing. Each worker waits at a shared start gate.
2. Once both workers are ready, record the start time with `std::chrono::steady_clock` and release the gate.
3. Record the stop time inside the producer after it observes the final batch acknowledgement. This includes the final arena reset for the custom pipeline, or completion of all packet deletions for the basic pipeline.
4. Join both workers, validate the results, and calculate throughput.

The timed interval includes allocation, initialization, queue operations, sequence checks, checksum accumulation, retries, batch waits, and memory recycling. Resource setup, thread creation, joins, final validation, and printing are outside the timer. Any additional storage allocations performed by `std::queue` during processing are included.

```text
Throughput = Messages processed / Elapsed seconds
```

## Release x64 Results

Each pipeline ran 50 times, alternating which one went first. Every run used a new process. The runs were started by a small separate program (not in this repository) that calls the two timing functions above and is built with the same Release x64 settings.

Machine: Intel Core i7-14650HX, Windows 11, plugged in, Balanced power plan. Visual Studio and a browser were open in the background, with about 6% CPU load just before the runs.

| Pipeline | Median messages/s | Min | Max | Median elapsed time |
| --- | --- | --- | --- | --- |
| Arena allocator + SPSC queue | 100.2 million | 51.5 million | 404.9 million | 0.084 s |
| `new/delete` + mutex-backed queue | 13.5 million | 10.9 million | 14.7 million | 0.620 s |

The custom pipeline's median throughput was about **7.4 times** the basic pipeline's for this workload.

All 100 runs passed validation: each processed 8,388,608 messages and produced the expected checksum of **35,184,376,283,136**.

![50 runs of each pipeline](images/pipeline-benchmark-runs.png)

## Why the Implementations Differ

The custom pipeline uses bump-pointer allocation and reuses its arena across batches. Its queue storage is allocated upfront, and pointer transfer does not acquire a mutex or allocate more queue storage. Each side also keeps a private copy of the other side's index and reloads the real one only when the queue looks full or empty.

The basic pipeline performs a heap allocation and deletion for every packet. Each push and pop also acquires a mutex, serializing access to the queue. These additional operations help explain the observed difference, but the measurements do not establish how much time each individual operation costs.

## Limitations

- **The custom pipeline varies a lot between runs.** Its fastest run was almost 8 times its slowest. Medians of separate blocks of 10 runs ranged from about 75 to 128 million messages/s, so the 7.4x speedup is approximate. The cause of this variation was not measured.
- **Results depend on the workload and machine.** CPU scheduling, background activity, caches, compiler settings, and execution order can affect the result. The main program runs each pipeline once, with the custom pipeline first, so a single run can land anywhere in the range above.
- **The comparison changes both allocation and queue design.** It measures their combined effect rather than isolating allocator savings from synchronization savings.
- **Throughput is not individual message latency.** These results do not establish a per-packet latency distribution or a fixed processing-time guarantee.
