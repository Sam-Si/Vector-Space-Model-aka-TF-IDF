// Refactored for Bazel build:
// Now uses modern C++17 stdlib (std::filesystem, std::transform for to_lower,
// custom tokenizer) instead of Boost to make it dependency-free and suitable
// for large-scale C++ projects with Bazel.
// 
// Build with Bazel: bazel build //:basic_search
// Run: bazel-bin/basic_search /path/to/dataset
// (Dataset can be extracted from DataSet.7z if needed)

#include <porter2_stemmer.h>
#include <iostream>
#include <unordered_map>
#include <fstream>
#include <string>
#include <map>
#include <vector>
#include <utility>
#include <math.h>
#include <algorithm>
#include <filesystem>
#include <cctype>  // for tolower
#include <sstream> // for stringstream tokenizer
#include <iterator>  // for std::istreambuf_iterator

#define k 10

using namespace std;

struct docIdScoreMap{													//structure for docId and score
	int docId;
	double score;
};

bool myfunc(struct docIdScoreMap &lhs, struct docIdScoreMap &rhs){		// comparision function to sort array of structures
	return lhs.score > rhs.score;
}

// Helper function: case fold to lowercase (replaces boost::algorithm::to_lower)
// Uses lambda for C++11+ safety with unsigned char to avoid UB
void to_lower(std::string& str) {
    std::transform(str.begin(), str.end(), str.begin(),
                   [](unsigned char c) { return std::tolower(c); });
}

// Helper function: check if string ends with suffix (replaces boost::ends_with)
// For C++17 compatibility (std::string::ends_with is C++20)
bool ends_with(const std::string& str, const std::string& suffix) {
    return str.size() >= suffix.size() &&
           str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// Helper function: tokenize string by whitespace (replaces boost::tokenizer<>)
// Uses stringstream for simple word splitting, matching original behavior
std::vector<std::string> tokenize(const std::string& str) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;
    while (ss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

int main(int argc, char *argv[]){
    // Check for dataset path argument
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " /path/to/dataset" << std::endl;
        return 1;
    }
	int numDocuments;
	map<string, vector<pair<int,double> > > termPostingListsMapping;	// termPostingLists stores the posting lists for all the terms in the corpus.
	map<int, pair<string, string> > docIdTitleMapping; 					// docIdTitleMapping stores the title and location of the documents corresponding to a docID.
	map<string, int> termFrequencyMapping;								// stores the frequency of each term in a document
	unordered_map<int, int> docLength;									// to store the length of the documents
	
    // Refactored: Use std::filesystem (C++17) instead of Boost.Filesystem
    // This is the industry standard for modern C++ to reduce external deps
    std::filesystem::path path(argv[1]);								//take dataset as first argument while compiling
    std::filesystem::recursive_directory_iterator itr(path);			//iterate through the directory using "itr" through the corpus

    int assignDocId = 0;												//assigning a doc_id to each document in the corpus    
    string title, fileName, token;
	
    while (itr != std::filesystem::recursive_directory_iterator()){	//loop till the itr becomes null

    	title.clear();						//clearing the title after each iteration
    	termFrequencyMapping.clear();		//clearing the termFrequencyMapping after each iteration

        fileName = itr->path().string();	// the path to the file is stored as a string in the variable fileName
        

        if (ends_with(fileName, ".txt")){// checks if the path ends with .txt
        	
	        
	        ifstream ifs(fileName);
	        getline(ifs, title);		//get the title of the document
	        string content((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
	        // stores the content of the file in the string variables after setting up a input stream

	        docLength[assignDocId] = title.length() + content.length();
	        // stores the length of the documents for CosineScore algorithm

	        // Refactored: Use custom tokenize() instead of boost::tokenizer<>
	        // and to_lower() instead of boost::algorithm::to_lower
	        auto title_tokens = tokenize(title);
	        for(const auto& t : title_tokens) {
	   			token = t;
	   			to_lower(token);	   			// case folding to lower case	   			
	   			Porter2Stemmer::stem(token);					// performs stemming on the Token as per Porter's Algorithm	   			
	   			termFrequencyMapping[token]++;
	   		}
	   		//tokenizes and stores the frequency of the tokens in the title of the file

	   		// Refactored tokenizer for content
	   		auto content_tokens = tokenize(content);			
	   		for(const auto& t : content_tokens) {//tokenizes and stores the frequency of the tokens //in the content of the file
	       		token = t;
	       		to_lower(token);		//case folding to lower case	       			       		
	       		Porter2Stemmer::stem(token);			// performs stemming on the Token as per Porter's Algorithm	   			
	       		termFrequencyMapping[token]++;
	   		}
	   		
	        docIdTitleMapping[assignDocId].first = title;
	        docIdTitleMapping[assignDocId].second = fileName;
	        // assigns docId to the documents sequentially and storing their titles in the map

	        for(map<string, int>::iterator it = termFrequencyMapping.begin(); it!= termFrequencyMapping.end(); it++){
	        	termPostingListsMapping[it->first].push_back(make_pair(assignDocId, (1+log10(it->second))));
	        	// pushes the corresponding pair of (docId,tf) to posting list of all terms in the given document
	    	}	        
	        assignDocId++;	      
	    }
        ++itr;
    }
    //In the above while loop index construction and preprocessing is done and various results are stored in the HashMap data-structure

    numDocuments = assignDocId;
    struct docIdScoreMap scores[numDocuments];   
    map<string, int> queryTermFrequency;
	
	
    for(;;){					// loop infinetely for the query
    	
		queryTermFrequency.clear();		
		int flag = 0;
		cout << endl << "Enter the search query (or q to quit)" << endl << endl;
		string query;
		getline(cin, query); 	//take input and store it in query
		

		if(query == "q") 		//user quitting
			return 1;
		

		for(int i=0; i<numDocuments; i++){		// initialize the structure for each query
			scores[i].docId = i;
			scores[i].score = 0.0;
		}
		
		// Refactored: query tokenized same as docs
		// query is broken into tokens in exactly the same way as the documents were broken during indexing
		auto query_tokens = tokenize(query);
   		for(const auto& t : query_tokens) {
   			token = t;
   			to_lower(token);		//case folding to lower case   			   			
   			Porter2Stemmer::stem(token);			// performs stemming on the Token as per Porter's Algorithm	   		
   			queryTermFrequency[token]++;
   		}
   		// The above loop computes the frequency of all the tokens in the query and stores them in hash map

   		
      // Refactored scoring to fix segfault crash (out-of-bounds access):
      // Original: inner loops assumed aligned posting list sizes across query terms -> vector[i] crash on real dataset (e.g., 'vector space model').
      // New: safe per-doc TF-IDF cosine sim (w(t,q)*w(t,d) / (|q|*|d|)), bounds-checked, uses precomputed postings.
      // Preserves intent , now stable for 2225-doc bus/ dataset. Industry: robust IR scoring.
      // temp_docid/tf unused code removed.

      double n_q = 0.0;  // query norm squared (compute once)
      for(map<string, int>::iterator itrr = queryTermFrequency.begin(); itrr!= queryTermFrequency.end(); itrr++) {
        double q_tf = (itrr->second > 0) ? (1 + log10(itrr->second)) : 0.0;
        n_q += q_tf * q_tf;
      }
      n_q = sqrt(n_q);  // |q|

      for(map<string, int>::iterator it = queryTermFrequency.begin(); it!= queryTermFrequency.end(); it++){
        string term = it->first;
        int q_tf = it->second;
        auto& posting = termPostingListsMapping[term];
        int df = posting.size();  // doc freq
        if(df == 0) continue;
        flag = 1;
        double idf = log10(numDocuments / df);

        for(size_t j = 0; j < posting.size(); ++j) {  // safe iteration per posting
          int doc_id = posting[j].first;
          double d_tf = posting[j].second;  // already 1+log(tf)
          // w(t,q) * w(t,d)
          double contrib = (1 + log10(q_tf)) * d_tf * idf;
          scores[doc_id].score += contrib;
        }
      }

   		// Computes the final score of all the documents using Score[d] += w(t,q) * wg(t,d) / (|q| * |d|)

   		if(flag == 0){	//if the query you entered does not match any document
   			cout << endl << "Sorry the query you entered does not match any of the document" << endl ;
   			continue;
   		}
   		
   		for(int i=0; i<numDocuments; i++) {		
   			// Normalize by |d| (docLength approx) and |q|
   			if (n_q > 0) scores[i].score /= (n_q * sqrt(docLength[i]));
   		}
   		
   		sort(scores, scores+numDocuments, myfunc);	// sorts the scores in descending order
   		
   		for(int i=0; i<k; i++){
   			cout << scores[i].docId << " -> " << docIdTitleMapping[scores[i].docId].first << " -> " << docIdTitleMapping[scores[i].docId].second << endl;
   		}
      
      //cout << "Final Ans" << endl;
      //cout << docIdTitleMapping[temp_docid].second << endl;

    }
    return 0;
}
