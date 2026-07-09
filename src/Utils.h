#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <vector>

class Utils {
public:
    // File utilities
    static bool fileExists(const std::string& filename);
    static std::vector<std::string> listMazeFiles(const std::string& directory);
    
    // String utilities
    static std::string trim(const std::string& str);
    static std::vector<std::string> split(const std::string& str, char delimiter);
    
    // Math utilities
    static float distance(float x1, float y1, float x2, float y2);
    static int manhattanDistance(int x1, int y1, int x2, int y2);
};

#endif