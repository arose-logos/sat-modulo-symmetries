#include "graph.hpp"

#include <stdexcept>

void printAdjacencyMatrix(const adjacency_matrix_t &matrix, const bool directed, const bool printFullMatrix)
{
    if (printFullMatrix)
    {
        for (auto row : matrix)
        {
            for (auto value : row)
                printf("%d ", value);
            printf("\n");
        }
    }
    else
    {
        printf("[");
        bool first = true;

        for (int i = 0; i < (int)matrix.size(); i++)
        {
            for (int j = directed ? 0 : i + 1; j < (int)matrix.size(); j++)
            {
                if (directed && i == j)
                    continue;
                if (matrix[i][j] == truth_value_true)
                {
                    if (!first)
                        printf(",");
                    printf("(%d,%d)", i, j);
                    first = false;
                }
            }
        }
        printf("]\n");
    }
}

GraphHandler::GraphHandler(int vertices, bool directed, int overlayingGraphs)
    : vertices(vertices), directed(directed), overlayingGraphs(overlayingGraphs)
{
    if (overlayingGraphs < 1)
        throw std::invalid_argument("overlayingGraphs must be at least 1");
    if (directed && overlayingGraphs > 1)
        throw std::invalid_argument("multi-graph mode currently supports undirected graphs only");

    if (directed)
        edgesPerLayer = vertices * vertices - vertices;
    else
        edgesPerLayer = vertices * (vertices - 1) / 2;

    numVariables = edgesPerLayer * overlayingGraphs;

    // Layer-0 edge variables (for single-graph compatibility)
    vertexPair2Lit = vector<vector<lit_t>>(vertices, vector<lit_t>(vertices, 0));
    int counter = 1;
    for (int i = 0; i < vertices; i++)
    {
        for (int j = directed ? 0 : i + 1; j < vertices; j++)
        {
            if (directed && i == j)
                continue;
            vertexPair2Lit[i][j] = counter++;

            if (!directed)
                vertexPair2Lit[j][i] = vertexPair2Lit[i][j];
        }
    }

    // Multi-layer table: for overlayingGraphs > 1, layers 0..L-1 each have their own edge variables.
    // Variables are laid out as: layer 0 vars 1..edgesPerLayer, layer 1 vars edgesPerLayer+1..2*edgesPerLayer, etc.
    if (overlayingGraphs >= 1)
    {
        vertexPair2LitMulti = vector<vector<vector<lit_t>>>(
            overlayingGraphs, vector<vector<lit_t>>(vertices, vector<lit_t>(vertices, 0)));
        for (int layer = 0; layer < overlayingGraphs; layer++)
        {
            int layerOffset = layer * edgesPerLayer;
            int innerCounter = 1;
            for (int i = 0; i < vertices; i++)
            {
                for (int j = directed ? 0 : i + 1; j < vertices; j++)
                {
                    if (directed && i == j)
                        continue;
                    vertexPair2LitMulti[layer][i][j] = layerOffset + innerCounter;
                    if (!directed)
                        vertexPair2LitMulti[layer][j][i] = vertexPair2LitMulti[layer][i][j];
                    innerCounter++;
                }
            }
        }
    }
}

vector<lit_t> GraphHandler::graph2assignment(const adjacency_matrix_t &matrix)
{
    vector<lit_t> assignment;
    for (int i = 0; i < vertices; i++)
    {
        for (int j = directed ? 0 : i + 1; j < vertices; j++)
        {
            if (matrix[i][j] == truth_value_true)
                assignment.push_back(vertexPair2Lit[i][j]);
            else if (matrix[i][j] == truth_value_false)
                assignment.push_back(-vertexPair2Lit[i][j]);
        }
    }
    return assignment;
}

adjacency_matrix_t GraphHandler::assignment2graph(const vector<truth_value_t> &assignment)
{
    adjacency_matrix_t matrix(vertices, vector<truth_value_t>(vertices, truth_value_unknown));
    for (int i = 0; i < vertices; i++)
    {
        for (int j = directed ? 0 : i + 1; j < vertices; j++)
        {
            if (assignment[vertexPair2Lit[i][j]] == truth_value_true)
                matrix[i][j] = truth_value_true;
            else if (assignment[vertexPair2Lit[i][j]] == truth_value_false)
                matrix[i][j] = truth_value_false;

            if (!directed)
            {
                // make symmetric
                matrix[j][i] = matrix[i][j];
            }
        }
    }
    return matrix;
}

clause_t GraphHandler::theClauseThatBlocks(const forbidden_graph_t &fg)
{
    clause_t clause;
    for (auto signedEdge : fg)
    {
        auto edge = signedEdge.second;
        if (signedEdge.first == truth_value_true)
            clause.push_back(-vertexPair2Lit[edge.first][edge.second]);
        else // assum that not truth_value_unknown
            clause.push_back(vertexPair2Lit[edge.first][edge.second]);
    }
    return clause;
}

vector<adjacency_matrix_t> GraphHandler::assignment2graphMulti(const vector<truth_value_t> &assignment)
{
    vector<adjacency_matrix_t> matrices(overlayingGraphs,
        adjacency_matrix_t(vertices, vector<truth_value_t>(vertices, truth_value_unknown)));
    for (int layer = 0; layer < overlayingGraphs; layer++)
    {
        for (int i = 0; i < vertices; i++)
        {
            for (int j = directed ? 0 : i + 1; j < vertices; j++)
            {
                if (directed && i == j)
                    continue;
                lit_t var = vertexPair2LitMulti[layer][i][j];
                if (assignment[var] == truth_value_true)
                    matrices[layer][i][j] = truth_value_true;
                else if (assignment[var] == truth_value_false)
                    matrices[layer][i][j] = truth_value_false;
                if (!directed)
                    matrices[layer][j][i] = matrices[layer][i][j];
            }
        }
    }
    return matrices;
}

clause_t GraphHandler::theClauseThatBlocksMulti(const vector<forbidden_graph_t> &fgs)
{
    clause_t clause;
    for (int layer = 0; layer < (int)fgs.size(); layer++)
    {
        for (auto signedEdge : fgs[layer])
        {
            auto edge = signedEdge.second;
            if (signedEdge.first == truth_value_true)
                clause.push_back(-vertexPair2LitMulti[layer][edge.first][edge.second]);
            else
                clause.push_back(vertexPair2LitMulti[layer][edge.first][edge.second]);
        }
    }
    return clause;
}

clause_t GraphHandler::solutionBlockingClause(const vector<truth_value_t> &assignment)
{
    clause_t clause;
    for (int i = 1; i <= numVariables; i++)
    {
        if (assignment[i] == truth_value_true)
            clause.push_back(-i);
        else if (assignment[i] == truth_value_false)
            clause.push_back(i);
    }
   
    return clause;
}

int GraphHandler::numAssigned(const vector<truth_value_t> &assignment)
{
    int num = 0;
    for (int i = 1; i <= numVariables; i++)
    {
        if (assignment[i] != truth_value_unknown)
            num++;
    }
    return num;
}

void GraphHandler::printCube(const vector<truth_value_t> &assignment)
{
    printf("a");
    for (int i = 1; i <= numVariables; i++)
    {
        if (assignment[i] == truth_value_true)
            printf(" %d", i);
        else if (assignment[i] == truth_value_false)
            printf(" %d", -i);
    }
    printf(" 0\n");
}
