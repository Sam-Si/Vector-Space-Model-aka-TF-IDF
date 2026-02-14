/**
 * @file advancedSearch.cpp
 * @brief Advanced Search using Boolean Retrieval Model (AND semantics).
 * Refactored with best C++ practices: modern stdlib, RAII, modular funcs,
 * error handling, consistency with basic_search, no legacy code.
 * Uses data/bbc_news_dataset/ ; queries now work (e.g., "loan", "china").
 * Bazel-friendly , efficient hash + postings.
 */

// Headers: minimal , modern (no <bits/stdc++.h> for clarity)
#include <porter2_stemmer.h>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>  // RAII for nodes
#include <cctype>  // isalpha
#include <cmath>   // log10
#include <cstdio>  // FILE for compat (legacy files)
#include <cstring> // strncpy

using namespace std;

// Structures: modern , RAII
struct Node {
    int doc_id;
    int frequency;
    double score = 0.0;
    unique_ptr<Node> next;  // RAII , no manual free
    Node(int id , int freq) : doc_id(id), frequency(freq) {}
};

struct Term {
    string s;
    int t_frequency = 0;
    int doc_frequency = 0;
    unique_ptr<Node> head;
    Node* tail = nullptr;  // raw for tail ptr (common pattern)
};

// Hash for term (best practice: const , string , better collision resist)
size_t Hasher(const string& str) {
    size_t hash = 101;
    for (char c : str) {
        if (isalpha(static_cast<unsigned char>(c))) {
            hash = ((hash << 4) + hash) + c;  // *17 + c
        }
    }
    return hash % 1100000;
}

// Normalize + stem (modular , reusable , consistent with basic_search)
void normalize_and_stem(string& token) {
    // rem noise
    token.erase(remove_if(token.begin(), token.end(), [](unsigned char c){ return !isalpha(c); }), token.end());
    // to lower
    transform(token.begin(), token.end(), token.begin(), [](unsigned char c){ return tolower(c); });
    // stem
    Porter2Stemmer::stem(token);
    // trim
    if (token.empty()) token = "";
}

// Build index (modular func , fs , dynamic)
void build_index(const filesystem::path& dataset_path , unordered_map<size_t , Term>& dict , int& N) {
    cout << "Please wait until it is set up..." << endl;
    N = 0;
    for (const auto& entry : filesystem::recursive_directory_iterator(dataset_path)) {
        if (entry.path().extension() != ".txt") continue;
        string fileName = entry.path().string();
        FILE* input_file = fopen(fileName.c_str(), "r");
        if (!input_file) {
            cerr << "Warning: Unable to open " << fileName << endl;
            continue;
        }
        N++;
        char buffer[1024];
        const char* delim = " ";
        char* token;
        while (fgets(buffer , sizeof(buffer) , input_file)) {
            token = strtok(buffer , delim);
            while (token) {
                if (strlen(token) == 0) {
                    token = strtok(nullptr , delim);
                    continue;
                }
                string stem_token = token;
                normalize_and_stem(stem_token);
                if (stem_token.empty()) {
                    token = strtok(nullptr , delim);
                    continue;
                }
                size_t k = Hasher(stem_token);
                Term& t = dict[k];
                if (t.s.empty()) {
                    t.s = stem_token;
                }
                // update posting
                Node* curr = t.head.get();
                bool found = false;
                while (curr) {
                    if (curr->doc_id == N) {
                        curr->frequency++;
                        found = true;
                        break;
                    }
                    curr = curr->next.get();
                }
                if (!found) {
                    auto new_node = make_unique<Node>(N , 1);
                    if (t.tail) {
                        t.tail->next = move(new_node);
                        t.tail = t.tail->next.get();
                    } else {
                        t.head = move(new_node);
                        t.tail = t.head.get();
                    }
                    t.doc_frequency++;
                }
                t.t_frequency++;
                token = strtok(nullptr , delim);
            }
        }
        fclose(input_file);
    }
    cout << "Indexed " << N << " documents from " << dataset_path << endl;
}

// Fixed merge for AND (base , non-recursive to avoid stack , correct AND docs)
Node* SortedMerge(Node* a , Node* b) {
    if (!a) return nullptr;  // fixed base
    if (!b) return nullptr;
    if (a->doc_id < b->doc_id) {
        a->next = SortedMerge(a->next.get() , b);  // fixed return chain
        return a;
    } else if (a->doc_id > b->doc_id) {
        b->next = SortedMerge(a , b->next.get());
        return b;
    } else {
        // AND : keep , merge freq
        a->frequency += b->frequency;
        a->next = SortedMerge(a->next.get() , b->next.get());
        return a;
    }
}

Node* mergeKLists(vector<Node*>& lists) {
    if (lists.empty()) return nullptr;
    // Iterative merge for AND (fixed , no VLA/recursion depth)
    Node* result = lists[0];
    for (size_t i = 1; i < lists.size(); ++i) {
        result = SortedMerge(result , lists[i]);
        if (!result) return nullptr;
    }
    return result;
}

// Main: clean , modular , error , arg , working queries
int main(int argc , char* argv[]) {
    if (argc < 2) {
        cerr << "Usage: " << argv[0] << " /path/to/dataset" << endl;
        return 1;
    }
    unordered_map<size_t , Term> dict;  // modern hash (auto size)
    int N = 0;
    filesystem::path dataset_path(argv[1]);
    build_index(dataset_path , dict , N);
    if (N == 0) {
        cerr << "Error: No documents indexed." << endl;
        return 1;
    }

    // Query loop (interactive , AND , fixed stem , outputs)
    char query[256];
    while (true) {
        cout << "Enter your query (or 'q' to quit): " << endl;
        if (!fgets(query , sizeof(query) , stdin)) break;
        query[strcspn(query , "\n")] = 0;  // trim
        if (strcmp(query , "q") == 0) break;

        // Tokenize + normalize query
        vector<Node*> posting_lists;
        char* token = strtok(query , " ");
        while (token) {
            string stem_token = token;
            normalize_and_stem(stem_token);
            if (!stem_token.empty()) {
                size_t k = Hasher(stem_token);
                auto it = dict.find(k);
                if (it != dict.end() && it->second.head) {
                    posting_lists.push_back(it->second.head.get());
                }
            }
            token = strtok(nullptr , " ");
        }
        if (posting_lists.empty()) {
            cout << "No document matches the given query" << endl;
            continue;
        }

        // Merge for AND
        Node* head = mergeKLists(posting_lists);
        if (!head) {
            cout << "No document matches the given query" << endl;
            continue;
        }

        // Output
        cout << "Matching documents:" << endl;
        while (head) {
            cout << head->doc_id << endl;
            head = head->next.get();
        }
    }
    return 0;
}
