#include <iostream>
#include <iomanip>
#include <cstring>
#include <cstdio>
#include <chrono>

using namespace std;

/*
    Supply Chain Optimization using a Multistage Graph (DAG)
    --------------------------------------------------------
    Requirements satisfied:
    1) DAG with >= 5 stages and >= 50 vertices
    2) Array-based representation for vertices, stages, and costs
    3) Backward Dynamic Programming shortest path algorithm
    4) Output minimum cost and optimal path
    5) Detailed comments + realistic supply chain hub labels
    6) Complexity analysis included in comments
    7) Real-world logistics mapping included in comments
*/

// ----------------------------- Constants -----------------------------
const int STAGES = 6;                 // At least 5 stages (we use 6)
const int V = 50;                     // At least 50 vertices (we use exactly 50)
const int INF = 1000000000;           // Large value to represent no edge
const int MEDIUM_DEMAND_UNITS = 70;   // Baseline (medium) shipment demand

// ----------------------- Experiment Toggle Flags -----------------------
const bool RUN_VALIDATION = true;
const bool RUN_STRESS_TEST = true;
const bool RUN_SCALABILITY_TEST = true;

// ----------------------- Array-Based Data Structures -----------------------
char vertexName[V][40];               // Vertex labels (array, not vector)
int stageOf[V];                       // stageOf[v] = stage index for vertex v
int stageStart[STAGES];               // Start index for each stage in vertex array
int stageSize[STAGES];                // Number of vertices in each stage
int costMatrix[V][V];                 // Adjacency matrix: costMatrix[v][u]
int distanceKm[V][V];                 // Distance component of edge
int handlingCost[V][V];               // Handling/transfer component of edge
int congestionPenalty[V][V];          // Delay/congestion component of edge
int capacityLimit[V][V];              // Capacity available on route
bool blockedRoute[V][V];              // Real-world blocked routes

int dpCost[V];                        // dpCost[v] = minimum cost from v to destination
int nextVertex[V];                    // nextVertex[v] = best next hop from v
long long edgesEvaluated = 0;         // Number of feasible edges checked in DP
int currentDemandUnits = MEDIUM_DEMAND_UNITS;
int sparseEdgesBeforeConstraints = 0;
int blockedEdgesCount = 0;
int capacityRejectedEdgesCount = 0;
int feasibleEdgesAfterConstraints = 0;
int blockedLossByStage[STAGES - 1];
int capacityLossByStage[STAGES - 1];

int absInt(int x) {
    return (x < 0) ? -x : x;
}

int deterministicHash(int a, int b, int c) {
    // Deterministic pseudo-random hash (keeps runs reproducible for submission)
    return (a * 73856093 + b * 19349663 + c * 83492791) & 0x7fffffff;
}

// ----------------------------- Helpers -----------------------------
void initializeGraph() {
    // Initialize all edges as absent (INF), and zero on diagonal for completeness.
    for (int i = 0; i < V; i++) {
        for (int j = 0; j < V; j++) {
            if (i == j) costMatrix[i][j] = 0;
            else costMatrix[i][j] = INF;
            distanceKm[i][j] = 0;
            handlingCost[i][j] = 0;
            congestionPenalty[i][j] = 0;
            capacityLimit[i][j] = 0;
            blockedRoute[i][j] = false;
        }
    }
    sparseEdgesBeforeConstraints = 0;
    blockedEdgesCount = 0;
    capacityRejectedEdgesCount = 0;
    feasibleEdgesAfterConstraints = 0;
    for (int s = 0; s < STAGES - 1; s++) {
        blockedLossByStage[s] = 0;
        capacityLossByStage[s] = 0;
    }

    // Stage layout (total = 50):
    // Stage 0:  3 nodes -> Global Supplier Sources
    // Stage 1: 12 nodes -> Regional Suppliers
    // Stage 2: 15 nodes -> Processing Plants
    // Stage 3: 10 nodes -> Distribution Centers
    // Stage 4:  8 nodes -> Retail Clusters
    // Stage 5:  2 nodes -> Final Customer Sinks
    stageSize[0] = 3;
    stageSize[1] = 12;
    stageSize[2] = 15;
    stageSize[3] = 10;
    stageSize[4] = 8;
    stageSize[5] = 2;

    // Compute stage starting indices.
    stageStart[0] = 0;
    for (int s = 1; s < STAGES; s++) {
        stageStart[s] = stageStart[s - 1] + stageSize[s - 1];
    }

    // Assign stage for each vertex using arrays.
    for (int s = 0; s < STAGES; s++) {
        for (int i = 0; i < stageSize[s]; i++) {
            int v = stageStart[s] + i;
            stageOf[v] = s;
        }
    }

    // Build realistic names for each supply chain layer.
    for (int i = 0; i < stageSize[0]; i++) {
        int v = stageStart[0] + i;
        snprintf(vertexName[v], sizeof(vertexName[v]), "Source_GlobalSupplier_%02d", i + 1);
    }

    for (int i = 0; i < stageSize[1]; i++) {
        int v = stageStart[1] + i;
        snprintf(vertexName[v], sizeof(vertexName[v]), "Supplier_R%02d", i + 1);
    }

    for (int i = 0; i < stageSize[2]; i++) {
        int v = stageStart[2] + i;
        snprintf(vertexName[v], sizeof(vertexName[v]), "Plant_P%02d", i + 1);
    }

    for (int i = 0; i < stageSize[3]; i++) {
        int v = stageStart[3] + i;
        snprintf(vertexName[v], sizeof(vertexName[v]), "DC_D%02d", i + 1);
    }

    for (int i = 0; i < stageSize[4]; i++) {
        int v = stageStart[4] + i;
        snprintf(vertexName[v], sizeof(vertexName[v]), "Retail_C%02d", i + 1);
    }

    for (int i = 0; i < stageSize[5]; i++) {
        int v = stageStart[5] + i;
        snprintf(vertexName[v], sizeof(vertexName[v]), "Destination_FinalCustomer_%02d", i + 1);
    }

    /*
        Construct sparse edges ONLY between consecutive stages (i -> i+1).
        Sparsity logic:
        - Keep edges where hubs are geographically "near" in index OR sampled by hash.
        - Remove others to simulate unavailable contractual or physical routes.
        - Keep reproducible deterministic behavior (no runtime randomness).

        Constraint model:
        - blockedRoute[v][u] marks lanes temporarily unavailable.
        - capacityLimit[v][u] must satisfy scenario demand, otherwise lane is unusable.

        Enhanced logistics cost:
        - distance factor (distanceKm -> transport cost)
        - handling cost (loading/unloading and transfer)
        - congestion/delay penalty
    */
    for (int s = 0; s < STAGES - 1; s++) {
        int fromStart = stageStart[s];
        int fromEnd = fromStart + stageSize[s] - 1;
        int toStart = stageStart[s + 1];
        int toEnd = toStart + stageSize[s + 1] - 1;

        for (int v = fromStart; v <= fromEnd; v++) {
            for (int u = toStart; u <= toEnd; u++) {
                int i = v - fromStart; // local index in stage s
                int j = u - toStart;   // local index in stage s+1

                int h = deterministicHash(v + 1, u + 1, s + 3);
                int alignment = absInt(i - j);

                // 1) Sparsity decision: only a subset of stage-to-stage edges are active.
                bool keepByProximity = (alignment <= 2);
                bool keepBySample = (h % 100 < 35); // ~35% random-like retention
                bool keepEdge = keepByProximity || keepBySample;
                if (!keepEdge) continue;
                sparseEdgesBeforeConstraints++;

                // 2) Real-world constraints on route feasibility.
                blockedRoute[v][u] = ((h / 7) % 100 < 8); // ~8% blocked lanes
                capacityLimit[v][u] = 45 + (h % 81);      // 45..125 units

                // 3) Cost components tied to logistics interpretation.
                distanceKm[v][u] = 120 + 18 * s + 10 * alignment + (h % 25);
                handlingCost[v][u] = 7 + ((i * 5 + j * 3 + s) % 10);

                int utilizationPercent = (currentDemandUnits * 100) / capacityLimit[v][u];
                if (utilizationPercent > 95) congestionPenalty[v][u] = 18;
                else if (utilizationPercent > 85) congestionPenalty[v][u] = 10;
                else if (utilizationPercent > 70) congestionPenalty[v][u] = 5;
                else congestionPenalty[v][u] = 2;

                // If route is blocked or capacity cannot satisfy demand, route is unavailable.
                if (blockedRoute[v][u]) {
                    blockedEdgesCount++;
                    blockedLossByStage[s]++;
                    continue;
                }
                if (capacityLimit[v][u] < currentDemandUnits) {
                    capacityRejectedEdgesCount++;
                    capacityLossByStage[s]++;
                    continue;
                }

                int transportCost = distanceKm[v][u] / 8; // cost proportional to distance
                int edgeCost = transportCost + handlingCost[v][u] + congestionPenalty[v][u];
                costMatrix[v][u] = edgeCost;
                feasibleEdgesAfterConstraints++;
            }
        }
    }
}

void shortestPathBackwardDP(int source, int destination) {
    // Initialize DP arrays.
    for (int v = 0; v < V; v++) {
        dpCost[v] = INF;
        nextVertex[v] = -1;
    }

    // Base case: cost at destination is 0.
    dpCost[destination] = 0;
    edgesEvaluated = 0;

    /*
        Backward DP over vertices in reverse topological order.
        Because vertices are arranged stage-wise from source to destination,
        iterating v from V-2 down to 0 is valid.

        Transition:
            dpCost[v] = min over u in next stage (
                            costMatrix[v][u] + dpCost[u]
                        )
    */
    for (int v = V - 2; v >= 0; v--) {
        int currentStage = stageOf[v];

        // Destination has no outgoing stage.
        if (currentStage == STAGES - 1) continue;

        int nextStage = currentStage + 1;
        int toStart = stageStart[nextStage];
        int toEnd = toStart + stageSize[nextStage] - 1;

        for (int u = toStart; u <= toEnd; u++) {
            if (costMatrix[v][u] >= INF) continue; // no edge
            edgesEvaluated++;
            if (dpCost[u] >= INF) continue;        // unreachable next node

            int candidate = costMatrix[v][u] + dpCost[u];
            if (candidate < dpCost[v]) {
                dpCost[v] = candidate;
                nextVertex[v] = u;
            }
        }
    }
}

void demonstrateCostRecurrence(int v) {
    cout << "DP recurrence demonstration for vertex " << v << " (" << vertexName[v] << "):\n";
    if (stageOf[v] >= STAGES - 1) {
        cout << "  Vertex is in final stage, so cost[" << v << "] = 0.\n\n";
        return;
    }

    int nextStage = stageOf[v] + 1;
    int toStart = stageStart[nextStage];
    int toEnd = toStart + stageSize[nextStage] - 1;

    bool hasCandidate = false;
    for (int u = toStart; u <= toEnd; u++) {
        if (costMatrix[v][u] >= INF || dpCost[u] >= INF) continue;
        hasCandidate = true;
        int candidate = costMatrix[v][u] + dpCost[u];
        cout << "  via u=" << u
             << ": cost[" << v << "→" << u << "] + cost[" << u << "] = "
             << costMatrix[v][u] << " + " << dpCost[u]
             << " = " << candidate << "\n";
    }

    if (!hasCandidate) {
        cout << "  No feasible next-stage transition, so cost[" << v << "] = INF\n\n";
        return;
    }

    if (dpCost[v] >= INF) {
        cout << "  Therefore cost[" << v << "] = INF under current constraints.\n\n";
    } else {
        cout << "  Therefore cost[" << v << "] = min(...) = " << dpCost[v] << "\n\n";
    }
}

void printStageSummary() {
    cout << "=== Multistage Supply Chain Graph Summary ===\n";
    cout << "Total stages  : " << STAGES << "\n";
    cout << "Total vertices: " << V << "\n\n";

    for (int s = 0; s < STAGES; s++) {
        int st = stageStart[s];
        int en = st + stageSize[s] - 1;
        cout << "Stage " << s << " -> vertices [" << st << " ... " << en << "]"
             << " (count = " << stageSize[s] << ")\n";
    }

    cout << "Sparse candidate edges before constraints: " << sparseEdgesBeforeConstraints << "\n";
    cout << "Edges removed by blocked-route constraint  : " << blockedEdgesCount << "\n";
    cout << "Edges removed by capacity constraint       : " << capacityRejectedEdgesCount << "\n";
    cout << "Feasible sparse edges after constraints    : " << feasibleEdgesAfterConstraints << "\n\n";
}

void printRobustnessReport() {
    int isolatedCount = 0;
    cout << "=== Robustness Checks ===\n";

    for (int v = 0; v < V; v++) {
        bool hasOut = false;
        bool hasIn = false;
        int s = stageOf[v];

        if (s < STAGES - 1) {
            int toStart = stageStart[s + 1];
            int toEnd = toStart + stageSize[s + 1] - 1;
            for (int u = toStart; u <= toEnd; u++) {
                if (costMatrix[v][u] < INF) {
                    hasOut = true;
                    break;
                }
            }
        } else {
            hasOut = true; // Destination stage is allowed to have no outgoing edges
        }

        if (s > 0) {
            int fromStart = stageStart[s - 1];
            int fromEnd = fromStart + stageSize[s - 1] - 1;
            for (int p = fromStart; p <= fromEnd; p++) {
                if (costMatrix[p][v] < INF) {
                    hasIn = true;
                    break;
                }
            }
        } else {
            hasIn = true; // Source stage is allowed to have no incoming edges
        }

        if (!hasIn || !hasOut) {
            isolatedCount++;
            cout << "Warning: Potentially isolated node -> " << v
                 << " (" << vertexName[v] << "), hasIn=" << hasIn
                 << ", hasOut=" << hasOut << "\n";
        }
    }

    if (isolatedCount == 0) {
        cout << "No isolated nodes detected under stage-wise connectivity checks.\n";
    }
    cout << "\n";
}

void printOptimalPath(int source, int destination) {
    if (dpCost[source] >= INF) {
        cout << "Supply chain infeasible under current constraints\n";
        return;
    }

    cout << "Minimum Supply Chain Cost: " << dpCost[source] << "\n";
    cout << "Edges evaluated by DP: " << edgesEvaluated << "\n";
    cout << "Optimal Path (vertex indices): ";

    int cur = source;
    int hops = 0;
    while (cur != -1) {
        cout << cur;
        if (cur == destination) break;
        cout << " → ";
        cur = nextVertex[cur];
        hops++;
    }
    cout << "\n\n";
    cout << "Path length (number of hops): " << hops << "\n\n";

    cout << "Optimal Path (hub names):\n";
    cur = source;
    while (cur != -1) {
        cout << "  [Stage " << stageOf[cur] << "] " << vertexName[cur];
        if (cur == destination) break;
        cout << "\n    |\n    v\n";
        cur = nextVertex[cur];
    }
    cout << "\n";

    cout << "Stage-wise cost contributions:\n";
    cur = source;
    while (cur != -1 && cur != destination) {
        int nxt = nextVertex[cur];
        if (nxt == -1) break;

        int s = stageOf[cur];
        int transportCost = distanceKm[cur][nxt] / 8;
        int totalEdge = costMatrix[cur][nxt];

        cout << "  Stage " << s << " -> " << (s + 1)
             << ": total=" << totalEdge
             << " (transport=" << transportCost
             << ", handling=" << handlingCost[cur][nxt]
             << ", congestion=" << congestionPenalty[cur][nxt]
             << ", capacity=" << capacityLimit[cur][nxt] << ")\n";

        cur = nxt;
    }
    cout << "\n";
}

void printExplanationSection() {
    cout << "=== Concise Explanation ===\n";
    cout << "1) Realism improvement: Sparse edges plus blocked and capacity-constrained routes model\n";
    cout << "   practical lane availability and shipment feasibility in supply networks.\n";
    cout << "2) Matrix vs list trade-off: Adjacency matrix is simple and direct for dense checks but uses O(V^2)\n";
    cout << "   space/time scanning; adjacency list is more scalable for sparse logistics graphs with O(V+E).\n";
    cout << "3) Why backward DP is optimal: In a multistage DAG, each node only depends on the next stage,\n";
    cout << "   so solving from destination backward guarantees globally optimal substructure decisions.\n\n";
}

void extractPathForAnalysis(int source, int destination, int pathVertices[], int &pathCount, int &hops) {
    pathCount = 0;
    hops = 0;
    for (int i = 0; i < V; i++) pathVertices[i] = -1;

    if (dpCost[source] >= INF) return;

    int cur = source;
    while (cur != -1 && pathCount < V) {
        pathVertices[pathCount++] = cur;
        if (cur == destination) break;
        cur = nextVertex[cur];
        hops++;
    }
}

bool arePathsEqual(const int pathA[], int lenA, const int pathB[], int lenB) {
    if (lenA != lenB) return false;
    for (int i = 0; i < lenA; i++) {
        if (pathA[i] != pathB[i]) return false;
    }
    return true;
}

void printFormalDPEquationSection() {
    cout << "=== Formal DP Equation ===\n";
    cout << "For each vertex v in stage i:\n";
    cout << "  dp[v] = min over u in stage (i+1) of (cost[v][u] + dp[u])\n";
    cout << "Boundary condition:\n";
    cout << "  dp[destination] = 0\n\n";
}

void runForwardDPValidation(int source, int destination) {
    int forwardCost[V];
    for (int i = 0; i < V; i++) forwardCost[i] = INF;
    forwardCost[source] = 0;

    for (int s = 0; s < STAGES - 1; s++) {
        int fromStart = stageStart[s];
        int fromEnd = fromStart + stageSize[s] - 1;
        int toStart = stageStart[s + 1];
        int toEnd = toStart + stageSize[s + 1] - 1;

        for (int v = fromStart; v <= fromEnd; v++) {
            if (forwardCost[v] >= INF) continue;
            for (int u = toStart; u <= toEnd; u++) {
                if (costMatrix[v][u] >= INF) continue;
                int candidate = forwardCost[v] + costMatrix[v][u];
                if (candidate < forwardCost[u]) {
                    forwardCost[u] = candidate;
                }
            }
        }
    }

    cout << "Validation (Backward DP vs Forward DP): ";
    bool backwardFeasible = (dpCost[source] < INF);
    bool forwardFeasible = (forwardCost[destination] < INF);
    if (!backwardFeasible && !forwardFeasible) {
        cout << "MATCH (both report infeasible)\n";
    } else if (backwardFeasible && forwardFeasible && dpCost[source] == forwardCost[destination]) {
        cout << "MATCH (cost = " << dpCost[source] << ")\n";
    } else {
        cout << "MISMATCH (backward=";
        if (backwardFeasible) cout << dpCost[source];
        else cout << "INF";
        cout << ", forward=";
        if (forwardFeasible) cout << forwardCost[destination];
        else cout << "INF";
        cout << ")\n";
    }
}

void applyEdgeCaseMode(int mode, int source, int destination) {
    // mode 0: fully blocked network
    // mode 1: only deterministic backbone edges active
    // mode 2: fully dense stage-to-stage connectivity
    for (int s = 0; s < STAGES - 1; s++) {
        int fromStart = stageStart[s];
        int fromEnd = fromStart + stageSize[s] - 1;
        int toStart = stageStart[s + 1];
        int toEnd = toStart + stageSize[s + 1] - 1;
        for (int v = fromStart; v <= fromEnd; v++) {
            for (int u = toStart; u <= toEnd; u++) {
                costMatrix[v][u] = INF;
            }
        }
    }

    if (mode == 0) return;

    if (mode == 1) {
        // Deterministic single chain from source to destination.
        int localIdx[STAGES] = {0, 2, 4, 2, 3, 1};
        localIdx[0] = 0;
        localIdx[STAGES - 1] = destination - stageStart[STAGES - 1];
        for (int s = 0; s < STAGES - 1; s++) {
            int v = stageStart[s] + localIdx[s];
            int u = stageStart[s + 1] + localIdx[s + 1];
            int align = absInt(localIdx[s] - localIdx[s + 1]);
            distanceKm[v][u] = 110 + 15 * s + 9 * align;
            handlingCost[v][u] = 8 + (s % 5);
            congestionPenalty[v][u] = 2;
            capacityLimit[v][u] = 200;
            blockedRoute[v][u] = false;
            costMatrix[v][u] = distanceKm[v][u] / 8 + handlingCost[v][u] + congestionPenalty[v][u];
        }
        return;
    }

    // mode == 2: fully dense connectivity between consecutive stages
    for (int s = 0; s < STAGES - 1; s++) {
        int fromStart = stageStart[s];
        int fromEnd = fromStart + stageSize[s] - 1;
        int toStart = stageStart[s + 1];
        int toEnd = toStart + stageSize[s + 1] - 1;
        for (int v = fromStart; v <= fromEnd; v++) {
            for (int u = toStart; u <= toEnd; u++) {
                int i = v - fromStart;
                int j = u - toStart;
                int align = absInt(i - j);
                distanceKm[v][u] = 115 + 12 * s + 7 * align;
                handlingCost[v][u] = 6 + ((i + j + s) % 7);
                congestionPenalty[v][u] = 1;
                capacityLimit[v][u] = 300;
                blockedRoute[v][u] = false;
                costMatrix[v][u] = distanceKm[v][u] / 8 + handlingCost[v][u] + congestionPenalty[v][u];
            }
        }
    }
}

void runEdgeCaseTestingMode(int source, int destination) {
    cout << "=== Edge Case Testing Mode ===\n";
    const char* caseNames[3] = {
        "Fully blocked network",
        "Only backbone edges active",
        "Fully dense connectivity"
    };

    for (int mode = 0; mode < 3; mode++) {
        cout << "-- " << caseNames[mode] << " --\n";
        initializeGraph();
        applyEdgeCaseMode(mode, source, destination);
        shortestPathBackwardDP(source, destination);
        if (dpCost[source] >= INF) {
            cout << "Result: Infeasible\n";
        } else {
            cout << "Result: Feasible, cost=" << dpCost[source] << "\n";
            printOptimalPath(source, destination);
        }
        cout << "\n";
    }
}

void printMemoryUsageEstimate() {
    long long matrixBytes = 1LL * V * V * (int)sizeof(int);
    long long boolBytes = 1LL * V * V * (int)sizeof(bool);
    long long edgeLikeArrays = 5LL * matrixBytes + boolBytes;
    long long approxE = 272; // typical sparse candidate count in this setup
    long long adjListBytes = approxE * (3LL * (long long)sizeof(int)); // to, cost, next/metadata

    cout << "=== Memory Usage Estimate ===\n";
    cout << "Adjacency-matrix style (cost + attributes arrays): ~" << edgeLikeArrays << " bytes\n";
    cout << "Adjacency-list style (sparse, approximate): ~" << adjListBytes << " bytes\n\n";
}

void runScalabilityExperiment() {
    cout << "=== Scalability Experiment ===\n";
    const int sizes[3] = {20, 50, 100};
    const int simStages = 5;
    const int MAXN = 100;
    int simCost[MAXN][MAXN];
    int simDp[MAXN];

    cout << left << setw(10) << "V"
         << setw(18) << "Edges Evaluated"
         << setw(16) << "Runtime (us)" << "\n";

    for (int t = 0; t < 3; t++) {
        int n = sizes[t];
        int stageStarts[simStages] = {0};
        int stageSizes[simStages] = {0};
        int base = n / simStages;
        int rem = n % simStages;
        for (int s = 0; s < simStages; s++) stageSizes[s] = base + (s < rem ? 1 : 0);
        for (int s = 1; s < simStages; s++) stageStarts[s] = stageStarts[s - 1] + stageSizes[s - 1];

        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                simCost[i][j] = (i == j) ? 0 : INF;
            }
            simDp[i] = INF;
        }

        for (int s = 0; s < simStages - 1; s++) {
            int fs = stageStarts[s], fe = fs + stageSizes[s] - 1;
            int ts = stageStarts[s + 1], te = ts + stageSizes[s + 1] - 1;
            for (int v = fs; v <= fe; v++) {
                for (int u = ts; u <= te; u++) {
                    int i = v - fs, j = u - ts;
                    int h = deterministicHash(v + 1, u + 1, s + 5);
                    bool keep = (absInt(i - j) <= 2) || (h % 100 < 40);
                    if (!keep) continue;
                    simCost[v][u] = 10 + 3 * s + absInt(i - j) + (h % 9);
                }
            }
        }

        int source = 0;
        int destination = n - 1;
        simDp[destination] = 0;
        long long evalEdges = 0;

        auto t0 = chrono::high_resolution_clock::now();
        for (int v = n - 2; v >= 0; v--) {
            int s = 0;
            while (s + 1 < simStages && !(v >= stageStarts[s] && v < stageStarts[s] + stageSizes[s])) s++;
            if (s == simStages - 1) continue;
            int ts = stageStarts[s + 1], te = ts + stageSizes[s + 1] - 1;
            for (int u = ts; u <= te; u++) {
                if (simCost[v][u] >= INF) continue;
                evalEdges++;
                if (simDp[u] >= INF) continue;
                int cand = simCost[v][u] + simDp[u];
                if (cand < simDp[v]) simDp[v] = cand;
            }
        }
        auto t1 = chrono::high_resolution_clock::now();
        long long us = chrono::duration_cast<chrono::microseconds>(t1 - t0).count();

        cout << left << setw(10) << n
             << setw(18) << evalEdges
             << setw(16) << us << "\n";

        (void)source;
    }
    cout << "\n";
}

int main() {
    int source = 0;
    int destination = V - 1;
    int demandScenarios[3] = {50, MEDIUM_DEMAND_UNITS, 110};
    const int SCENARIOS = 3;

    // Scenario result storage arrays (analysis-focused, no redesign)
    bool scenarioFeasible[SCENARIOS];
    int scenarioCost[SCENARIOS];
    int scenarioPathHops[SCENARIOS];
    int scenarioPathLen[SCENARIOS];
    int scenarioPathVertices[SCENARIOS][V];
    int scenarioBottleneckFrom[SCENARIOS];
    int scenarioBottleneckTo[SCENARIOS];
    int scenarioBottleneckBlocked[SCENARIOS];
    int scenarioBottleneckCapacity[SCENARIOS];
    int totalBlockedAllScenarios[STAGES - 1];
    int totalCapacityAllScenarios[STAGES - 1];

    for (int s = 0; s < STAGES - 1; s++) {
        totalBlockedAllScenarios[s] = 0;
        totalCapacityAllScenarios[s] = 0;
    }
    for (int k = 0; k < SCENARIOS; k++) {
        scenarioFeasible[k] = false;
        scenarioCost[k] = -1;
        scenarioPathHops[k] = -1;
        scenarioPathLen[k] = 0;
        scenarioBottleneckFrom[k] = -1;
        scenarioBottleneckTo[k] = -1;
        scenarioBottleneckBlocked[k] = 0;
        scenarioBottleneckCapacity[k] = 0;
        for (int i = 0; i < V; i++) scenarioPathVertices[k][i] = -1;
    }

    for (int k = 0; k < SCENARIOS; k++) {
        currentDemandUnits = demandScenarios[k];
        cout << "=== Scenario: Demand = " << currentDemandUnits << " ===\n";

        initializeGraph();
        printStageSummary();
        printRobustnessReport();

        auto scenarioStart = chrono::high_resolution_clock::now();
        shortestPathBackwardDP(source, destination);
        auto scenarioEnd = chrono::high_resolution_clock::now();
        long long runtimeUs = chrono::duration_cast<chrono::microseconds>(scenarioEnd - scenarioStart).count();
        demonstrateCostRecurrence(source);
        cout << "Runtime for scenario (backward DP): " << runtimeUs << " us\n";
        if (RUN_VALIDATION) {
            runForwardDPValidation(source, destination);
        }
        cout << "\n";

        // Identify per-scenario bottleneck stage transition (most lost edges).
        int bestStage = 0;
        int bestLoss = blockedLossByStage[0] + capacityLossByStage[0];
        for (int s = 0; s < STAGES - 1; s++) {
            int loss = blockedLossByStage[s] + capacityLossByStage[s];
            totalBlockedAllScenarios[s] += blockedLossByStage[s];
            totalCapacityAllScenarios[s] += capacityLossByStage[s];
            if (loss > bestLoss) {
                bestLoss = loss;
                bestStage = s;
            }
        }
        scenarioBottleneckFrom[k] = bestStage;
        scenarioBottleneckTo[k] = bestStage + 1;
        scenarioBottleneckBlocked[k] = blockedLossByStage[bestStage];
        scenarioBottleneckCapacity[k] = capacityLossByStage[bestStage];
        cout << "Bottleneck stage: Stage " << bestStage << " -> " << (bestStage + 1)
             << " (blocked losses=" << blockedLossByStage[bestStage]
             << ", capacity losses=" << capacityLossByStage[bestStage] << ")\n";

        if (dpCost[source] >= INF) {
            cout << "Supply chain infeasible under current constraints\n\n";
            scenarioFeasible[k] = false;
        } else {
            printOptimalPath(source, destination);
            scenarioFeasible[k] = true;
            scenarioCost[k] = dpCost[source];
            extractPathForAnalysis(source, destination, scenarioPathVertices[k], scenarioPathLen[k], scenarioPathHops[k]);
        }
    }

    cout << "=== Scenario Comparison Summary ===\n";
    cout << left << setw(10) << "Demand"
         << setw(14) << "Status"
         << setw(12) << "Cost"
         << setw(12) << "Path Length" << "\n";
    for (int k = 0; k < SCENARIOS; k++) {
        cout << left << setw(10) << demandScenarios[k];
        if (scenarioFeasible[k]) {
            cout << setw(14) << "Feasible"
                 << setw(12) << scenarioCost[k]
                 << setw(12) << scenarioPathHops[k] << "\n";
        } else {
            cout << setw(14) << "Infeasible"
                 << setw(12) << "-"
                 << setw(12) << "-" << "\n";
        }
    }
    cout << "\n";

    for (int k = 0; k < SCENARIOS - 1; k++) {
        if (scenarioFeasible[k] && scenarioFeasible[k + 1]) {
            bool samePath = arePathsEqual(
                scenarioPathVertices[k], scenarioPathLen[k],
                scenarioPathVertices[k + 1], scenarioPathLen[k + 1]
            );
            if (!samePath) {
                cout << "Optimal route changed between demand "
                     << demandScenarios[k] << " and " << demandScenarios[k + 1] << "\n";
            }
        }
    }
    cout << "\n";

    int firstInfeasibleDemand = -1;
    for (int k = 0; k < SCENARIOS; k++) {
        if (!scenarioFeasible[k]) {
            firstInfeasibleDemand = demandScenarios[k];
            break;
        }
    }

    int worstStageOverall = 0;
    int worstOverallLoss = totalBlockedAllScenarios[0] + totalCapacityAllScenarios[0];
    for (int s = 1; s < STAGES - 1; s++) {
        int totalLoss = totalBlockedAllScenarios[s] + totalCapacityAllScenarios[s];
        if (totalLoss > worstOverallLoss) {
            worstOverallLoss = totalLoss;
            worstStageOverall = s;
        }
    }

    cout << "=== Interpretation Insights ===\n";
    if (firstInfeasibleDemand != -1) {
        cout << "System becomes infeasible beyond demand = " << firstInfeasibleDemand << "\n";
    } else {
        cout << "System remains feasible for all tested demand scenarios.\n";
    }
    cout << "Most constraints occur at stage "
         << worstStageOverall << " -> " << (worstStageOverall + 1)
         << " (blocked=" << totalBlockedAllScenarios[worstStageOverall]
         << ", capacity=" << totalCapacityAllScenarios[worstStageOverall] << ")\n";
    cout << "Sensitivity note: As demand increases, more edges fail the capacity filter,\n";
    cout << "which can change the optimal route or make the supply chain infeasible.\n\n";
    cout << "Increasing demand increases congestion penalties and removes feasible routes.\n\n";

    printFormalDPEquationSection();
    printExplanationSection();
    printMemoryUsageEstimate();

    if (RUN_STRESS_TEST) {
        runEdgeCaseTestingMode(source, destination);
    }
    if (RUN_SCALABILITY_TEST) {
        runScalabilityExperiment();
    }

    /*
        ------------------------------------------------------------
        Complexity Analysis (Requested)
        ------------------------------------------------------------
        1) Using adjacency matrix:
           - We evaluate possible transitions from each vertex in stage i
             to all vertices in stage i+1.
           - In dense worst-case interpretation with matrix scanning:
                 Time = O(V^2)
           - Space for matrix:
                 O(V^2)

        2) Using adjacency list (conceptual alternative):
           - DP still runs in topological order for DAG.
           - Every vertex and edge processed once:
                 Time = O(V + E)
           - Space:
                 O(V + E)

        ------------------------------------------------------------
        Real-World Supply Chain Mapping
        ------------------------------------------------------------
        - Stage 0: Global raw material source.
        - Stage 1: Regional suppliers.
        - Stage 2: Processing/manufacturing plants.
        - Stage 3: Distribution centers.
        - Stage 4: Retail clusters.
        - Stage 5: Final customer demand point.
        - Each edge cost can represent transport, handling, delay risk,
          and operational overhead between consecutive logistics layers.
        - The computed shortest path gives the minimum-cost end-to-end
          shipment strategy through the network.
    */

    return 0;
}
