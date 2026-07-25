/**
 * Contains the information how the graph is represented and how to convert between the graph and the SAT problem.
 */

#ifndef GRAPH_HPP
#define GRAPH_HPP

#include "useful.h"

typedef std::vector<std::vector<truth_value_t>> adjacency_matrix_t;

// Print the adjacency matrix of a graph. If printFullMatrix is true, print the full matrix, otherwise only the edges as a python list.
void printAdjacencyMatrix(const adjacency_matrix_t &matrix, const bool directed, const bool printFullMatrix);

enum GraphFormat
{
    python_edge_list,
    full_matrix,
    graph6
};

// TODO maybe find better name
class GraphHandler
{
private:
    int vertices;
    int numVariables; // the number of variables to encode the combinatorial object (assuming that the first variables are used for encoding)
    int edgesPerLayer; // number of edge variables per overlay graph
    bool directed;
    int overlayingGraphs = 1; // number of overlaying graphs
    enum GraphFormat graphFormat = python_edge_list;

    vector<vector<lit_t>> vertexPair2Lit; // for each edge (i,j) the corresponding variable (layer 0)
    vector<vector<vector<lit_t>>> vertexPair2LitMulti; // [layer][i][j] = variable for edge (i,j) in layer `layer`

public:
    GraphHandler(int vertices, bool directed, int overlayingGraphs = 1);

    vector<lit_t> graph2assignment(const adjacency_matrix_t &matrix);             // Given a (partially defined) graph, return the corresponding literals of the defined edges
    adjacency_matrix_t assignment2graph(const vector<truth_value_t> &assignment); // Given an assignment, return the corresponding partially defined graph (layer 0)
    vector<adjacency_matrix_t> assignment2graphMulti(const vector<truth_value_t> &assignment); // Given an assignment, return all overlay graphs as a vector of matrices
    clause_t theClauseThatBlocks(const forbidden_graph_t &fg);                    // Given a forbidden graph, return the clause that blocks it
    clause_t theClauseThatBlocksMulti(const vector<forbidden_graph_t> &fgs);      // Given forbidden graphs for each layer, return the clause that blocks the combination
    clause_t solutionBlockingClause(const vector<truth_value_t> &assignment);     // Given an assignment, return the clause that blocks the corresponding (partially defined) graph

    void print(const adjacency_matrix_t matrix)
    {
        switch (graphFormat)
        {
        case python_edge_list:
            printAdjacencyMatrix(matrix, directed, false);
            break;
        case full_matrix:
            printAdjacencyMatrix(matrix, directed, true);
            break;
        case graph6:
            printf("ERROR: graph 6 format not implemented yet");
            EXIT_UNWANTED_STATE
        default:
            EXIT_UNWANTED_STATE
        }
    }

    void printMulti(const vector<adjacency_matrix_t> &matrices)
    {
        // Print each layer as a Python-list-style edge set; SMS format: one line per layer prefixed by "layer N:"
        for (int layer = 0; layer < (int)matrices.size(); layer++)
        {
            printf("layer %d: ", layer);
            print(matrices[layer]);
        }
    }

    int getNumVariables() { return numVariables; }
    int getNumLayers() { return overlayingGraphs; }
    int getEdgesPerLayer() { return edgesPerLayer; }
    vector<vector<lit_t>> getEdgeVariables() { return vertexPair2Lit; }
    vector<vector<vector<lit_t>>> getEdgeVariablesMulti() { return vertexPair2LitMulti; }
    int numAssigned(const vector<truth_value_t> &assignment); // number of assigned edge variables
    void printCube(const vector<truth_value_t> &assignment);
};

#endif