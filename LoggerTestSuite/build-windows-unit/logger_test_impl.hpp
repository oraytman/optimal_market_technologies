#include <winsock2.h>
#include <stdio.h>
#include <time.h>
#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <string>

#define LOG_LEVEL_DEBUG 0
#define LOG_LEVEL_INFO  1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_ERROR 3

class Logger {
public:
    Logger(std::string filename) {
        m_file.open(filename.c_str(), std::ios::app);
        m_lastError = NULL;
        m_levelNames[LOG_LEVEL_DEBUG] = "DEBUG";
        m_levelNames[LOG_LEVEL_INFO]  = "INFO";
        m_levelNames[LOG_LEVEL_WARN]  = "WARN";
        m_levelNames[LOG_LEVEL_ERROR] = "ERROR";
    }

    void log(int level, std::string component, char* message) {
        struct timeval now;
        readTestClock(now);

        m_recent.push_back(now);
        struct timeval oldest = m_recent.front();
        long elapsedUsec = (now.tv_sec - oldest.tv_sec) * 1000000L
                         + (now.tv_usec - oldest.tv_usec);
        if (elapsedUsec > 1000000L) {
            m_recent.pop_front();
        }

        if (level == LOG_LEVEL_ERROR) {
            m_lastError = message;
        }

        m_file << getTimestamp(now) << " [" << m_levelNames[level] << "] "
               << component << ": " << message << '\n';

        if (level <= LOG_LEVEL_INFO) {
            m_file.flush();
        }
    }

    int getMessagesLastSecond() {
        return m_recent.size();
    }

    char* getLastError() {
        return m_lastError;
    }

private:
    std::string getTimestamp(struct timeval tv) {
        time_t seconds = tv.tv_sec;
        char timeOfDay[16];
        strftime(timeOfDay, sizeof(timeOfDay), "%H:%M:%S", localtime(&seconds));
        char result[32];
        sprintf(result, "%s.%06ld", timeOfDay, static_cast<long>(tv.tv_usec));
        return result;
    }

    std::ofstream m_file;
    std::map<int, std::string> m_levelNames;
    std::list<struct timeval> m_recent;
    char* m_lastError;
};

