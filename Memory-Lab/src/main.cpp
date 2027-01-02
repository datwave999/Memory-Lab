#include "../tests/TestRunner.h"
#include "../benchmarks/BenchmarkRunner.h"
#include "../benchmarks/BasicPipeline.h"

int main()
{
	int testResult = RunArenaTests();
	testResult += RunSPSCTests();
	testResult += RunPipelineTests();
	if (testResult != 0) return 1;

	int benchmarkResult = RunArenaBenchmarks();
	benchmarkResult += RunPipelineBenchmarks();
	benchmarkResult += RunBaselineBenchmarks();
	if (benchmarkResult != 0) return 1;

	return 0;
}
