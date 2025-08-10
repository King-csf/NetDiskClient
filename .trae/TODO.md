# TODO:

- [x] 1: 分析当前ThreadTask实现的问题 (priority: High)
- [x] 2: 修改threadtask.h头文件，让ThreadTask继承QObject以支持信号槽 (priority: High)
- [x] 3: 修改threadtask.cpp实现异步网络请求，移除QEventLoop (priority: High)
- [x] 4: 修改mainwindow.cpp适配新的ThreadTask构造函数 (priority: High)
- [ ] 5: 编译项目检查是否有错误 (**IN PROGRESS**) (priority: High)
- [ ] 6: 测试多线程并行上传功能 (priority: Medium)
