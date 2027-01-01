#!/usr/bin/env bash
set -euo pipefail

version=${1:-release}
version=${version,,}
build_dir=$PWD/build-$version

echo "===== Building ====="
cmake -B $build_dir -DCMAKE_BUILD_TYPE=${version^} && cmake --build $build_dir

echo
echo "===== Testing ====="
for test_bin in $build_dir/*_tests; do
  if [[ -f $test_bin && -x $test_bin ]]; then
    echo
    echo "--- Running $(basename $test_bin) ---"
    $test_bin
  fi
done

echo
echo "===== Running ====="
mkdir -p $PWD/benchmarks/output
for bench_bin in $build_dir/bench_*; do
  if [[ -f $bench_bin && -x $bench_bin ]]; then
    bench_name=${bench_bin##*bench_}
    echo
    echo "--- Running $(basename $bench_bin) ---"
    $bench_bin --benchmark_out=benchmarks/output/$bench_name.json
  fi
done

echo
echo "===== Plotting ====="
python3 -m venv $PWD/.venv
source $PWD/.venv/bin/activate
pip install -r $PWD/requirements.txt
mkdir -p $PWD/benchmarks/plots
cd benchmarks
python3 plot_bench.py

