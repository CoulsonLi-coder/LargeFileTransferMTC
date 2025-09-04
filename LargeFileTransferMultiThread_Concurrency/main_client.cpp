#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fstream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>

// 存储服务端IP地址
std::string serverIp;
std::mutex ipMutex;
std::condition_variable ipCondition;
std::atomic<bool> running(true);

int udpSocket = -1;

// UDP监听器：接收服务端广播
void udpListener() {
    udpSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (udpSocket < 0) {
        std::cerr << "创建UDP socket失败" << std::endl;
        return;
    }

    // 设置socket选项，允许端口复用
    int opt = 1;
    if (setsockopt(udpSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        std::cerr << "设置UDP socket选项失败" << std::endl;
        close(udpSocket);
        return;
    }

    // 绑定到广播端口
    sockaddr_in serverAddr;
    std::memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(43547);

    if (bind(udpSocket, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cerr << "UDP绑定失败" << std::endl;
        close(udpSocket);
        return;
    }

    std::cout << "正在监听服务端广播..." << std::endl;

    while (running) {
        char buffer[1024] = {0};
        sockaddr_in clientAddr;
        socklen_t clientAddrLen = sizeof(clientAddr);

        ssize_t bytesRead = recvfrom(udpSocket, buffer, sizeof(buffer) - 1, 0,
                                    (struct sockaddr *)&clientAddr, &clientAddrLen);

        if (bytesRead < 0) {
            if (running) {
                std::cerr << "UDP接收失败" << std::endl;
            }
            break;
        }

        buffer[bytesRead] = '\0';
        std::string message(buffer);
        std::string subMessage_1 = message.substr(0, 24);
        // 解析服务端广播消息
        if (subMessage_1 == "LargeFileTransferServer:") {
            size_t ipStart = 24;
            size_t portStart = message.find(':', ipStart);
            if (portStart != std::string::npos) {
                std::string ip = message.substr(ipStart, portStart - ipStart);
                // 这里可以解析端口，但我们使用固定端口

                std::lock_guard<std::mutex> lock(ipMutex);
                serverIp = ip;
                std::cout << "发现服务端: " << serverIp << std::endl;
                ipCondition.notify_one();
            }
        }
    }

    close(udpSocket);
}

// 接收文件
void receiveFile(int socket) {
    // 先接收文件信息
    int fileNameLen;
    if (recv(socket, &fileNameLen, sizeof(fileNameLen), 0) != sizeof(fileNameLen)) {
        std::cerr << "接收文件名长度失败" << std::endl;
        return;
    }

    fileNameLen = ntohl(fileNameLen); // 网络字节序转主机字节序

    char* fileNameBuffer = new char[fileNameLen + 1];
    int recvLenght = recv(socket, fileNameBuffer, fileNameLen, 0);
    std::cout << "recvLenght: " << recvLenght << std::endl;
    std::cout << "fileNameLen: " << fileNameLen << std::endl;
    if (recvLenght != fileNameLen) {
        std::cerr << "接收文件名失败" << std::endl;
        delete[] fileNameBuffer;
        return;
    }
    fileNameBuffer[fileNameLen] = '\0';
    std::string fileName(fileNameBuffer);
    delete[] fileNameBuffer;

    long long fileSize;
    if (recv(socket, &fileSize, sizeof(fileSize), 0) != sizeof(fileSize)) {
        std::cerr << "接收文件大小失败" << std::endl;
        return;
    }
    fileSize = be64toh(fileSize); // 64位网络字节序转主机字节序

    std::cout << "准备接收文件: " << fileName << " (" << fileSize << " bytes)" << std::endl;

    // 确保/data目录存在
    system("mkdir -p /data");

    // 构建文件路径
    std::string filePath = "/data/" + fileName;

    // 打开文件
    std::ofstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "无法打开文件: " << filePath << std::endl;
        return;
    }

    // 接收文件内容
    const size_t bufferSize = 4096;
    char buffer[bufferSize];
    long long bytesReceived = 0;

    while (bytesReceived < fileSize) {
        ssize_t recvSize = recv(socket, buffer, std::min(bufferSize, (size_t)(fileSize - bytesReceived)), 0);
        if (recvSize <= 0) {
            std::cerr << "文件接收失败或连接断开" << std::endl;
            file.close();
            remove(filePath.c_str()); // 删除不完整的文件
            return;
        }

        file.write(buffer, recvSize);
        bytesReceived += recvSize;

        // 显示进度
        if (fileSize > 0) {
            int progress = (bytesReceived * 100) / fileSize;
            std::cout << "\r接收进度: " << progress << "% " << std::flush;
        }
    }

    std::cout << "\r文件接收完成: " << filePath << std::endl;
    file.close();
}

// TCP客户端：连接服务端并接收文件
void tcpClient() {
    while (running) {
        std::string ip;

        // 等待获取服务端IP
        {
            std::unique_lock<std::mutex> lock(ipMutex);
            ipCondition.wait(lock, []{
                std::cout << "serverIp: " << serverIp << std::endl;
                return !serverIp.empty() || !running;
            });

            if (!running) break;

            ip = serverIp;
            serverIp.clear(); // 处理完后清空，等待下一次连接
        }

        // 创建TCP socket
        int tcpSocket = socket(AF_INET, SOCK_STREAM, 0);
        if (tcpSocket < 0) {
            std::cerr << "创建TCP socket失败" << std::endl;
            continue;
        }

        // 连接服务端
        sockaddr_in serverAddr;
        std::memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(45329);

        if (inet_pton(AF_INET, ip.c_str(), &serverAddr.sin_addr) <= 0) {
            std::cerr << "无效的IP地址" << std::endl;
            close(tcpSocket);
            continue;
        }

        std::cout << "正在连接服务端 " << ip << "..." << std::endl;

        if (connect(tcpSocket, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) < 0) {
            std::cerr << "连接服务端失败" << std::endl;
            close(tcpSocket);
            continue;
        }

        std::cout << "成功连接到服务端" << std::endl;
        // 连接成功后，关闭UDP接收
        close(udpSocket);

        // 接收文件
        receiveFile(tcpSocket);

        // 关闭连接
        // close(tcpSocket);
        // std::cout << "与服务端的连接已关闭" << std::endl;
    }
}

int main() {
    std::cout << "大文件传输客户端启动" << std::endl;

    // 启动UDP监听器线程
    std::thread udpThread(udpListener);

    // 启动TCP客户端线程
    std::thread tcpThread(tcpClient);

    // 等待用户输入退出
    std::cout << "按Enter键退出..." << std::endl;
    std::cin.get();

    // 停止所有线程
    running = false;
    ipCondition.notify_one(); // 唤醒可能在等待的线程

    if (udpThread.joinable()) {
        udpThread.join();
    }

    if (tcpThread.joinable()) {
        tcpThread.join();
    }

    std::cout << "客户端已退出" << std::endl;
    return 0;
}
