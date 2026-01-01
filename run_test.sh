#!/bin/bash
set -e

if [ "$#" -ne 2 ]; then
    echo "Usage: $0 <scenario_name> <config_file>"
    exit 1
fi

SCENARIO=$1
CONFIG=$2

cd "$(dirname "$0")"

RUN_ID="run_${SCENARIO}"
mkdir -p "runs/${RUN_ID}"

# Read config parameters
PROFILE=$(python3 -c 'import sys, json; print(json.load(open(sys.argv[1])).get("failure_profile", "none"))' "$CONFIG")
NODE_ID=$(python3 -c 'import sys, json; print(json.load(open(sys.argv[1])).get("node_id", 0))' "$CONFIG")

# Generate metadata
cat << EOF > "runs/${RUN_ID}/run_metadata.json"
{
  "run_id": "${RUN_ID}",
  "git_commit": "$(git rev-parse HEAD || echo "unknown")",
  "random_seed": 42,
  "failure_profiles": {
    "node_${NODE_ID}": "${PROFILE}"
  }
}
EOF

# Start aggregator
export RUN_ID=${RUN_ID}
./build/aggregator 5000 &
AGG_PID=$!

sleep 1

# Start node
./build/sensor_node $CONFIG &
NODE_PID=$!

echo "Running scenario ${SCENARIO} for 15 seconds..."
sleep 15

# Kill them gracefully
kill $NODE_PID || true
kill $AGG_PID || true
wait $NODE_PID 2>/dev/null || true
wait $AGG_PID 2>/dev/null || true

echo "Analyzing ${RUN_ID}..."
python3 python/main.py ${RUN_ID}
echo "Done scenario ${SCENARIO}."
