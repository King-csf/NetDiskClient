#include "../include/NetDiskServer.h"
#include <fcntl.h>
#include <filesystem>
#include <memory>
#include <mutex>
#include <unistd.h>
#include <workflow/WFTask.h>
#include <workflow/WFTaskFactory.h>


NetDiskServer::NetDiskServer()
{

  WFHttpServer server([this](WFHttpTask *task)
                      { dealUrl(task); });

  if (server.start(8888) == 0)
  {                 // start server on port 8888
    std::getchar(); // press "Enter" to end.
    server.stop();
  }
}

void NetDiskServer::dealUrl(WFHttpTask *task)
{

  std::string url = std::string(task->get_req()->get_request_uri());
  std::cout << "url:" << url << std::endl;
  // 登录
  if ( url == "/login")
  {
    dealLogin(task);
  }
  else if (url.substr(0,12) == "/getFileList") 
  {
    dealSendFileList(task);
  }
  //新建文件夹
  else if(url == "/createDir")
  {
    dealCreateDir(task);
  }
  //上传文件
  else if(url.substr(0,7) == "/upload")
  {
    dealUploadFile(task);
  }
  //下载文件
  else if(url.substr(0,9) == "/download")
  {
    dealDownloadFile(task);
  }
  //获取下载文件信息
  else if( url.substr(0,16) == "/getDownloadInfo")
  {
    sendDownloadFileInfo(task);
  }
  //删除文件
  else if(url.substr(0,7) == "/delete")
  {
    dealDelFile(task);
  }
}

void NetDiskServer::dealDelFile(WFHttpTask *task)
{
  auto req = task->get_req();
  auto resp = task->get_resp();
  //获取文件
  std::string url = req->get_request_uri();
  std::string filePath = "../storage" + url.substr(7);

  if(fs::exists(filePath))
  {
    //文件夹：递归删除
    if(fs::is_directory(filePath))
    {
      fs::remove_all(filePath);
    }
    else {
      fs::remove(filePath);
    }
  }
  else 
  {
    resp->set_status_code("404");
  }

}

void NetDiskServer::dealDownloadFile(WFHttpTask *task)
{
  auto req = task->get_req();
  auto resp = task->get_resp();
  std::string method = req->get_method();
  
  //获取文件
  std::string url = req->get_request_uri();
  std::string filePath = "../storage" + url.substr(9);
  
  // 检查文件是否存在
  if (!fs::exists(filePath) || fs::is_directory(filePath)) {
    resp->set_status_code("404");
    resp->append_output_body("File not found");
    return;
  }
  
  // 获取文件大小
  uint64_t fileSize = fs::file_size(filePath);
  
  // 检查是否有Range头
  std::string rangeHeader = getHeader(req, "range");
  std::cout << "range:" << rangeHeader << std::endl;
  uint64_t start = 0;
  uint64_t end = fileSize - 1;
  bool isRangeRequest = false;
  
  if (!rangeHeader.empty()) {
    isRangeRequest = true;
    // 解析Range头，格式: bytes=start-end
    if (rangeHeader.substr(0, 6) == "bytes=") {
      std::string range = rangeHeader.substr(6);
      size_t dashPos = range.find('-');
      
      if (dashPos != std::string::npos) {
        std::string startStr = range.substr(0, dashPos);
        std::string endStr = range.substr(dashPos + 1);
        
        if (!startStr.empty()) {
          start = std::stoull(startStr);
        }
        if (!endStr.empty()) {
          end = std::stoull(endStr);
        }
        
        // 验证范围
        if (start >= fileSize) {
          resp->set_status_code("416"); // Range Not Satisfiable
          resp->add_header_pair("Content-Range", "bytes */" + std::to_string(fileSize));
          return;
        }
        
        if (end >= fileSize) {
          end = fileSize - 1;
        }
      }
    }
  }
  
  // 计算内容长度
  uint64_t contentLength = end - start + 1;
  
  // 检查内容长度是否合理（限制最大为100MB）
  const uint64_t MAX_CHUNK_SIZE = 100 * 1024 * 1024; // 100MB
  if (contentLength > MAX_CHUNK_SIZE) {
    contentLength = MAX_CHUNK_SIZE;
    end = start + contentLength - 1;
  }
  
  // 检查内容长度是否为0
  if (contentLength == 0) {
    resp->set_status_code("416"); // Range Not Satisfiable
    resp->add_header_pair("Content-Range", "bytes */" + std::to_string(fileSize));
    return;
  }
  
  // 打开文件
  int fd = open(filePath.c_str(), O_RDONLY);
  if (fd < 0) {
    resp->set_status_code("500");
    resp->append_output_body("Internal Server Error");
    return;
  }
  
  // 设置响应头 有Range头
  if (isRangeRequest) 
  {
    resp->set_status_code("206"); // Partial Content
    resp->add_header_pair("Content-Range", 
      "bytes " + std::to_string(start) + "-" + std::to_string(end) + "/" + std::to_string(fileSize));
  } else 
  {
    resp->set_status_code("200");
  }
  
  resp->add_header_pair("Content-Length", std::to_string(contentLength));
  resp->add_header_pair("Accept-Ranges", "bytes");
  resp->add_header_pair("Content-Type", "application/octet-stream");
  
  // // 获取文件名用于下载
  // std::string fileName = fs::path(filePath).filename().string();
  // resp->add_header_pair("Content-Disposition", "attachment; filename=\"" + fileName + "\"");
  
  char *buf = new(std::nothrow) char[contentLength];
  if (!buf) {
    ::close(fd);
    resp->set_status_code("500");
    resp->append_output_body("Memory allocation failed");
    return;
  }
  auto readTask = WFTaskFactory::create_pread_task(fd,buf,contentLength,start,
    [fd, buf](WFFileIOTask *readTask ){
      int ret = readTask->get_retval();
            auto *httpTask = static_cast<WFHttpTask *>(series_of(readTask)->get_context());
            auto *resp = httpTask->get_resp();

            if (ret < 0) {
                /* 读文件失败 */
                resp->set_status_code("500");
                resp->append_output_body("Read file error");
                delete[] buf;  // 释放内存
            } else {
                /* 把读到的内容写进 HTTP body */
                resp->append_output_body_nocopy(buf, ret);
                // 注意：append_output_body_nocopy会接管buf的所有权，不需要手动delete
            }

            ::close(fd);
  });
  
  // 设置context，这样回调函数才能获取到httpTask
  series_of(task)->set_context(task);
  series_of(task)->push_back(readTask);
}

void NetDiskServer::sendDownloadFileInfo(WFHttpTask *task)
{
  auto req = task->get_req();
  auto resp = task->get_resp();
  //获取文件
  std::string url = req->get_request_uri();
  std::string filePath = "../storage" + url.substr(16);

  json j;
  //j["isDirectory"] = fs::is_directory(filePath) ? "true" : "false";
  //非文件夹
  if(!fs::is_directory(filePath))
  {
    j["isDirectory"] = "false";
    j["size"] = fs::file_size(filePath);
    resp->append_output_body(j.dump());
  }
  //文件夹
  else 
  {
    j["isDirectory"] = "true";
    j["files"] = json::parse(getUserFileName(filePath));
    resp->append_output_body(j.dump());
  }

}

void NetDiskServer::dealUploadFile(WFHttpTask * task)
{
  auto req = task->get_req();
  std::string method = std::string(req->get_method());
  //获取文件传输信息
  if(method == "GET")
  {
    getUploadFileInfo(task);
  }
  //接收文件
  else if(method == "POST")
  {
    recvUploadFile(task);
  }
}


void NetDiskServer::getUploadFileInfo(WFHttpTask * task)
{
  auto req = task->get_req();
  std::string url = req->get_request_uri();
  std::string filePath = "../storage" + url.substr(7);
  auto fileSize = getHeader(req,"file-size");
  auto chunkNum = getHeader(req,"thread-num");
  // std::cout << "fileSize :" << fileSize << std::endl
  //           << "chunkNum :" << chunkNum << std::endl;
  
  std::string query = "select JsonInfo from fileContinue where path = '" + filePath + "';";
  //std::cout << query << std::endl;

  auto mysqlTask = WFTaskFactory::create_mysql_task(
      "mysql://root:123456@127.0.0.1:3306/NetDisk?character_set=utf8",
      5, [task,this,filePath,fileSize,chunkNum](WFMySQLTask *sqlTask)
      {

        //任务是否执行成功
        if (sqlTask->get_state() != WFT_STATE_SUCCESS)
        {
          std::cout << "连接失败" << std::endl;
          auto httpRes = task->get_resp();
          httpRes->append_output_body("NO Record");
          return;
        }

        

        auto sqlRes = sqlTask->get_resp();
        
        //请求:失败
        if(sqlRes->get_packet_type() == MYSQL_PACKET_ERROR)
        {
          //std::cout << "qwe" << std::endl;
          auto httpRes = task->get_resp();
          httpRes->append_output_body("NO Record");
          return;
        }

        createUploadTask(filePath,fileSize,chunkNum);
        
        protocol::MySQLResultCursor cursor(sqlRes);
        //未查询到
        if(cursor.get_rows_count() == 0)
        {
          auto httpRes = task->get_resp();
          httpRes->append_output_body("NO Record");
          return;
        }
        else
        {
          std::vector<protocol::MySQLCell> row;
          cursor.fetch_row(row);
          std::string content = row[0].as_string();
          auto httpRes = task->get_resp();
          httpRes->append_output_body(content);
          return;
        }
      });


  mysqlTask->get_req()->set_query(query);
  
  auto *series = series_of(task);    
  series->push_back(mysqlTask);


}

void NetDiskServer::recvUploadFile(WFHttpTask * task)
{
  //std::cout << "run recvUploadFile" << std::endl;
  
  auto req = task->get_req();
  auto resp = task->get_resp();

  std::string url = req->get_request_uri();
  std::string filePath = "../storage" + url.substr(7);
  int chunkId = 0;

  std::shared_ptr<UploadFile> file;
  {
    std::lock_guard<std::mutex> lock{upmtx};
    if(uploadList.find(filePath) == uploadList.end())
      return;
    file = uploadList[filePath];
  }

  if(!getHeader(req, "result").empty())
  {
    std::lock_guard<std::mutex> lock{upmtx};
    close(file->fd);
    uploadList.erase(file->fileName);
    std::cout << "传输结束"  << std::endl;

    return;
  }

  try{
    chunkId = std::stoi(getHeader(req,"chunk-id"));
  }catch (const std::invalid_argument& e)
  {
    std::cout << "出错" << std::endl;
  }

  
  //写入文件
  const void *body = nullptr;
  size_t size = 0;
  if (req->get_parsed_body(&body, &size) && body && size > 0)
  {
    // std::cout << "recvUploadFile: chunkId=" << chunkId
    //       << " offset=" << file->chunk[chunkId].chunkStart + file->chunk[chunkId].haveUpload
    //       << " size=" << size << std::endl;
    pwrite(file->fd, body, size, file->chunk[chunkId].chunkStart + file->chunk[chunkId].haveUpload);
    
    file->chunk[chunkId].setHaveUploadSize(size);
    resp->set_status_code("200");
    resp->append_output_body("done");
  }

  
}

void NetDiskServer::dealSendFileList(WFHttpTask *task)
{
  auto req = task->get_req();
  auto resp = task->get_resp();
  std::string url = std::string(task->get_req()->get_request_uri());
  std::string dirPath = "../storage" + url.substr(12);
  std::cout << "url：" << url << std::endl;
  std::cout << "文件夹：" << dirPath << std::endl;
  //把文件内容解析为JSON发送
  std::string sendContent = getUserFileName(dirPath);

  resp->append_output_body(sendContent);
}

void NetDiskServer::dealCreateDir(WFHttpTask * task)
{
  //获取请求体
  auto httpReq = task->get_req();
  const void *body = nullptr;
  size_t size = 0;
  if (!(httpReq->get_parsed_body(&body, &size) && body && size > 0))
  {
    auto httpRes = task->get_resp();
    httpRes->append_output_body("createDir failed");
    return;
  }
  //解析创建文件夹信息
  json j = json::parse(std::string((char *)(body)));
  std::string dirName = j["dirName"].get<std::string>();
  //std::cout << "dirName : " << dirName << std::endl;
  std::string dirPath = "../storage/" + dirName;
  bool res = fs::create_directory(dirPath);
  //创建失败
  if(!res)
  {
    auto httpRes = task->get_resp();
    httpRes->append_output_body("createDir failed");
    return;
  }
  auto ftime = fs::last_write_time(dirPath);

  auto httpRes = task->get_resp();
  httpRes->append_output_body(FileOp::getFileLastModTime(ftime));

}


void NetDiskServer::dealLogin(WFHttpTask *task)
{
  std::cout << "run dealLogin" << std::endl;
  //获取请求体
  protocol::HttpRequest *httpReq = task->get_req();
  const void *body = nullptr;
  size_t size = 0;
  if (!(httpReq->get_parsed_body(&body, &size) && body && size > 0))
  {
    auto httpRes = task->get_resp();
    httpRes->append_output_body("login failed");
    return;
  }

  //解析登录信息
  json j = json::parse(std::string((char *)(body)));
  std::string account = j["account"].get<std::string>();
  std::string query = "select * from user where account = '" + account + "' and password = '" + j["password"].get<std::string>() + "';";
  std::cout << query << std::endl;


  auto mysqlTask = WFTaskFactory::create_mysql_task(
      "mysql://root:123456@127.0.0.1:3306/NetDisk?character_set=utf8",
      5, [task,account,this](WFMySQLTask *sqlTask)
      {

        //任务是否执行成功
        if (sqlTask->get_state() != WFT_STATE_SUCCESS)
        {
          std::cout << "连接失败" << std::endl;
          auto httpRes = task->get_resp();
          httpRes->append_output_body("login failed");
          return;
        }


        auto sqlRes = sqlTask->get_resp();
        
        //请求:失败
        if(sqlRes->get_packet_type() == MYSQL_PACKET_ERROR)
        {
          //std::cout << "qwe" << std::endl;
          auto httpRes = task->get_resp();
          httpRes->append_output_body("login failed");
          return;
        }
        
        protocol::MySQLResultCursor cursor(sqlRes);
        //未查询到
        if(cursor.get_rows_count() == 0)
        {
          auto httpRes = task->get_resp();
          httpRes->append_output_body("login failed");
          return;
        }
        else
        {
          //获取首页文件
          std::string userFile = getUserFileName("../storage/" + account);
          auto httpRes = task->get_resp();
          httpRes->append_output_body(userFile);
          return;
        }
      });


  mysqlTask->get_req()->set_query(query);
  
  auto *series = series_of(task);    
  series->push_back(mysqlTask);

}

std::string NetDiskServer::getUserFileName(std::string path)
{
  if(!fs::is_directory(path))
  {
    std::string ret = "NOT DIR";
    return ret;
  }
  //获取用户存储的文件夹下的文件
  //std::cout << "filePath: " << filePath << std::endl;
   
  json res = json::array();

    for (auto &entry : fs::directory_iterator(path))
    {
      json j;

      auto fileName = entry.path().filename();
      j["filename"] = fileName;

      if(!entry.is_directory())
      {
        auto size = entry.file_size();
        j["size"] = std::to_string(size);
      }
      else
      {
        j["size"] = "-";
      }

      //上次修改时间
      fs::file_time_type ftime = fs::last_write_time(entry);
      std::string timeStr = FileOp::getFileLastModTime(ftime);
      j["time"] = timeStr;

      res.push_back(j);
    }


    return res.dump();
  
}

bool NetDiskServer::loginCheck(WFHttpTask */*task*/)
{
  // mysql://用户名:密码@主机:端口/数据库名称?character_set=charset

  return true;
}

NetDiskServer::~NetDiskServer() {}

std::string NetDiskServer::getHeader(protocol::HttpRequest *httpReq,std::string header)
{
    auto parser = httpReq->get_parser();

    // 初始化头部迭代器
    http_header_cursor_t cursor;
    http_header_cursor_init(&cursor, parser); // 初始化迭代器指向头部链表

    // 存储头部字段的指针和长度
    const void *header_name = nullptr;
    size_t name_len = 0;
    const void *header_value = nullptr;
    size_t value_len = 0;

    std::string target_value;

    // 遍历所有头部字段
    while (http_header_cursor_next(&header_name, &name_len,
                                   &header_value, &value_len, &cursor) == 0)
    {
        std::string current_name(static_cast<const char *>(header_name), name_len);
        //std::cout << "header : " << current_name << "  " << std::string((char *)header_value);
        if (current_name == header)
        {
            //std::cout << "header : " << current_name << "  " << std::string((char *)header_value);
            target_value = std::string(static_cast<const char *>(header_value), value_len);
            break; 
        }
    }

    return target_value;

}

void NetDiskServer::createUploadTask(std::string filePath,std::string fileSize,std::string chunkNum)
{
  std::cout << "run createUploadTask" << std::endl;
 // std::cout << fileSize << " " << chunkNum << std::endl;

  std::lock_guard<std::mutex> lock{upmtx};
  // 上传列表没有
  if (uploadList.find(filePath) == uploadList.end())
  {
    this->uploadList[filePath] = std::make_shared<UploadFile>();
    auto uploadFile = this->uploadList[filePath];
    try
    {
      uploadFile->chunkNum = std::stoi(chunkNum);
      uploadFile->fileSize = std::stoi(fileSize);
    }
    catch(std::invalid_argument& e)
    {
      std::cout << "出错2"<< '\n';
      return;
    }
    
    uploadFile->fileName = filePath;
    uploadFile->chunkSize = uploadFile->fileSize / uploadFile->chunkNum;
    uploadFile->isEnd = false;
    uploadFile->isError = false;
    //打开文件
    int fd = uploadFile->fd = open(filePath.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0644);
    ftruncate(fd,uploadFile->fileSize);

    for(uint64_t i = 0; i < uploadFile->chunkNum;i++)
    {
      FileChunk fileChunk(i,uploadFile->chunkSize);
      std::cout << "chunkid: " << i 
                << "   chunkStart: " << fileChunk.chunkStart
                <<"    chunkSize: " << fileChunk.chunkSize << std::endl;
      uploadFile->chunk.push_back(std::move(fileChunk));
    }
  }
}
