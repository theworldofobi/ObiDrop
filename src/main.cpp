#include <iostream>
#include <string>
#include <fstream>
#include <cstdlib>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

std::string getContentType(const std::string& path)
{
  if (path.ends_with(".html"))                           { return "text/html"; }
  if (path.ends_with(".css"))                            { return "text/css"; }
  if (path.ends_with(".js"))                             { return "text/javascript"; }
  if (path.ends_with(".png"))                            { return "image/png"; }
  if (path.ends_with(".jpg") || path.ends_with(".jpeg")) { return "image/jpeg"; }
  if (path.ends_with(".pdf"))                            { return "application/pdf"; }
  if (path.ends_with(".gif"))                            { return "image/gif"; }
  if (path.ends_with(".mp4"))                            { return "video/mp4"; }
  return "text/plain"; // fallback
}

std::string readFile(const std::string& path)
{
  std::ifstream file(path, std::ios::binary);
  if (!file.is_open()) return "";
  return std::string(
    (std::istreambuf_iterator<char>(file)),
    std::istreambuf_iterator<char>()
  );
}

std::string buildResponse(int status, const std::string& statusText,
            const std::string& contentType, const std::string& body)
{
  return "HTTP/1.1 " + std::to_string(status) + " " + statusText + "\r\n"
    + "Content-Type: "   + contentType + "\r\n"
    + "Content-Length: " + std::to_string(body.size()) + "\r\n"
    + "\r\n"
    + body;
}

std::string getHeader(const std::string& request, const std::string& name)
{
  size_t pos = request.find(name + ": ");
  if (pos == std::string::npos) return "";
  size_t start = pos + name.size() + 2;
  size_t end   = request.find("\r\n", start);
  return request.substr(start, end - start);
}

void handleUpload(const std::string& request, const std::string& body)
{
  std::string contentType = getHeader(request, "Content-Type");
  size_t boundaryPos = contentType.find("boundary=");
  if (boundaryPos == std::string::npos)
  {
    std::cerr << "No boundary found in Content-Type\n";
    return;
  }
  std::string boundary = "--" + contentType.substr(boundaryPos + 9);

  std::string destination, url;

  size_t pos{};
  while (true)
  {
    pos = body.find(boundary, pos);
    if (pos == std::string::npos) break;
    pos += boundary.size();

    if (body.substr(pos, 2) == "--") break;
    pos += 2; 
    
    size_t headerEnd = body.find("\r\n\r\n", pos);
    if (headerEnd == std::string::npos) break;

    std::string partHeaders = body.substr(pos, headerEnd - pos);
    size_t contentStart = headerEnd + 4; 
    
    size_t contentEnd = body.find("\r\n" + boundary, contentStart);
    if (contentEnd == std::string::npos) break;

    std::string content = body.substr(contentStart, contentEnd - contentStart);

    if (partHeaders.find("name=\"destination\"") != std::string::npos)
    {
      destination = content;
      std::cout << "Destination: " << destination << "\n";
    }
    else if (partHeaders.find("name=\"url\"") != std::string::npos)
    {
      url = content;
      std::cout << "URL: " << url << "\n";
    }
    else if (partHeaders.find("name=\"file\"") != std::string::npos)
    {
      
      size_t fnPos = partHeaders.find("filename=\"");
      if (fnPos == std::string::npos) { pos = contentEnd; continue; }
      size_t fnStart = fnPos + 10;
      size_t fnEnd   = partHeaders.find("\"", fnStart);
      std::string filename = partHeaders.substr(fnStart, fnEnd - fnStart);

      if (!filename.empty() && !content.empty())
      {
        std::string outPath = std::string(getenv("HOME")) + "/Downloads/" + filename;
        std::ofstream outFile(outPath, std::ios::binary);
        outFile.write(content.data(), content.size());
        std::cout << "Saved: " << outPath << "\n";
      }
    }

    pos = contentEnd;
  }

  if (destination == "chrome" && !url.empty())
  {
    std::string cmd = "xdg-open \"" + url + "\" &";
    system(cmd.c_str());
    std::cout << "Opening in browser: " << url << "\n";
  }
}

int main()
{
  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd == -1)
  {
    std::cerr << "Socket creation failed\n";
    return 1;
  }

  int opt = 1;
  setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  struct sockaddr_in server_addr{};
  server_addr.sin_family      = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port        = htons(8080);

  if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0)
  {
    std::cerr << "Bind failed\n";
    return 1;
  }

  if (listen(server_fd, 5) < 0)
  {
    std::cerr << "Listen failed\n";
    return 1;
  }

  std::cout << "ObiDrop running on port 8080\n";
  std::cout << "Open http://10.0.0.108:8080 on device\n";

  while (true)
  {
    struct sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);
    int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
    if (client_fd < 0)
    {
      std::cerr << "Accept failed\n";
      continue;
    }

    std::string request;
    char buffer[4096];
    ssize_t bytes;

    while ((bytes = read(client_fd, buffer, sizeof(buffer))) > 0)
    {
      request.append(buffer, bytes);
      if (request.find("\r\n\r\n") != std::string::npos) { break; }
    }

    size_t methodEnd = request.find(' ');
    size_t pathEnd   = request.find(' ', methodEnd + 1);
    std::string method = request.substr(0, methodEnd);
    std::string path   = request.substr(methodEnd + 1, pathEnd - methodEnd - 1);

    std::cout << method << ' ' << path << "\n";

    if (method == "GET")
    {
      std::string filePath = (path == "/") ? "../web/index.html" : "../web" + path;
      std::string body     = readFile(filePath);

      std::string response = body.empty()
        ? buildResponse(404, "Not Found", "text/plain", "404 - Not Found")
        : buildResponse(200, "OK", getContentType(filePath), body);

      write(client_fd, response.c_str(), response.size());
    }
    else if (method == "POST" && path == "/upload")
    {
      
      std::string clStr  = getHeader(request, "Content-Length");
      size_t contentLength = clStr.empty() ? 0 : std::stoul(clStr);

      size_t headerEnd  = request.find("\r\n\r\n") + 4;
      std::string body  = request.substr(headerEnd);

      while (body.size() < contentLength)
      {
        bytes = read(client_fd, buffer, sizeof(buffer));
        if (bytes <= 0) break;
        body.append(buffer, bytes);
      }

      handleUpload(request, body);

      std::string response =
        "HTTP/1.1 303 See Other\r\n"
        "Location: /\r\n"
        "Content-Length: 0\r\n"
        "\r\n";
      write(client_fd, response.c_str(), response.size());
    }
    else
    {
      std::string response = buildResponse(404, "Not Found", "text/plain", "404 - Not Found");
      write(client_fd, response.c_str(), response.size());
    }

    close(client_fd);
  }

  close(server_fd);
  return 0;
}
