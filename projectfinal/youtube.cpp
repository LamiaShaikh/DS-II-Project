#include <iostream>
#include <vector>
#include <string>
#include <map>
#include <fstream>
#include <iomanip>
#include "CountMinSketch.h"
#include "CountSketch.h"
#include "StreamGenerators.h"

int main() {
    // 1. Setup Human-Readable Names for the demo
    std::map<int, std::string> videoNames = {
        {1, "Viral Cat Video"}, {2, "Lo-Fi Beats"}, {3, "C++ Tutorial"},
        {4, "Cooking Show"},    {5, "Tech Review"}, {6, "Unboxing"},
        {7, "Comedy Skit"},     {8, "Travel Vlog"}
    };

    std::cout << "--- YouTube Real-time View Estimator Demo ---\n";
    std::cout << "Simulating 10,000 views using only 64 units of memory...\n\n";

    // 2. Generate a Zipfian Stream (High skew = Viral content)
    StreamGenerator gen(100); 
    auto stream = gen.generate_zipfian(10000, 1.1);
    auto truth = gen.get_ground_truth(stream);

    // 3. Initialize Sketches with a very small budget (Width=64)
    CountMinSketch cms(64, 5);
    CountSketch cs(64, 5);

    // 4. Process the "Live Stream" (One-pass)
    for (int videoID : stream) {
        cms.update(videoID);
        cs.update(videoID);
    }

    // 5. Output results for the Python Visualizer
    std::ofstream csv("youtube_results.csv");
    csv << "Video,True_Views,CMS_Estimate,CS_Estimate\n";

    std::cout << std::left << std::setw(20) << "Video Title" 
              << " | " << std::setw(10) << "True" 
              << " | " << std::setw(10) << "CMS (Min)" 
              << " | " << std::setw(10) << "CS (Median)" << "\n";
    std::cout << std::string(60, '-') << "\n";

    for (int i = 1; i <= 8; ++i) {
        std::string name = videoNames[i];
        int t = truth[i];
        int cms_est = cms.query(i);
        int cs_est = cs.query(i);

        std::cout << std::left << std::setw(20) << name 
                  << " | " << std::setw(10) << t 
                  << " | " << std::setw(10) << cms_est 
                  << " | " << std::setw(10) << cs_est << "\n";

        csv << name << "," << t << "," << cms_est << "," << cs_est << "\n";
    }
    csv.close();
    std::cout << "\nResults saved to youtube_results.csv for visualization.\n";

    return 0;
}