# LinkLib 图书馆信息管理系统

LinkLib 是用 C++11 和 Win32 编写的图书馆信息管理系统。在「书目」里搜索、编辑图书，在「借阅」里登记借还，在「统计」里查看月度借出量和逾期清单。数据保存在本地 CSV 文件中。

## 从源码运行

在 Windows 上安装带有 `g++` 的 MinGW-w64。打开仓库根目录，在 PowerShell 中运行以下命令。

```powershell
cd .\LinkLib
.\build.bat
.\LinkLib.exe
```

编译会覆盖子目录里的同名程序。修改源码后需要重新编译。程序从可执行文件旁边的 `data` 目录读取数据，退出时自动保存。试用时建议先复制一份目录，避免改动原始数据。

## 试借一本书

1. 按 `Ctrl+F` 搜索示例书号 `1000002`，选中状态为「在馆」的《算法设计 第1版》。
2. 点「登记借出」，输入学号 `20260001` 和借出日 `20240229`。保存后，图书状态变为「借出」，借阅次数从 10 变为 11。
3. 在「书目」里选中同一本书，点「登记归还」。先试填 `20240228`，程序应提示归还日期不能早于借出日期。重新打开归还表单，使用原学号和 `20240229` 归还，状态恢复为「在馆」。

默认借期为 30 天，可在「设置」中调整。有逾期未还图书的读者需先还清逾期图书，才能继续借阅。

## 样例数据

以下文件位于 [LinkLib/data](LinkLib/data/)。记录数按仓库提供的初始样例计算。

| 文件 | 内容 | 读法 |
| --- | --- | --- |
| [books.csv](LinkLib/data/books.csv) | 200 条书目 | 书号、书名、类别、状态、借阅次数、入库日。状态 0、1、2、3 依次表示在馆、借出、预约和注销 |
| [loans.csv](LinkLib/data/loans.csv) | 41 条借阅记录 | 学号、书号、借出日、归还日。归还日为 `0` 表示尚未归还 |
| [ops.log](LinkLib/data/ops.log) | 程序操作日志 | 记录新增、修改、借还等操作 |

例如，`books.csv` 中的 `1000002,算法设计 第1版,B,0,10,20210202` 表示该书于 2021 年 2 月 2 日入库，当前在馆，已借阅 10 次。部分历史借阅记录的书号不在当前书目中，试借时请选一条在馆书目。

## 小组成员及分工

下表按已合并的代码和文档归纳，成员使用 GitHub 用户名。

| 成员 | 主要工作 | 相关记录 |
| --- | --- | --- |
| [mjctang](https://github.com/mjctang) | 书目存储、借阅和逾期处理，整合小组修改 | [借阅逻辑](https://github.com/mjctang/LinkLib/commit/35f343d)、[逾期功能](https://github.com/mjctang/LinkLib/commit/e1838fa) |
| [shitianchen01](https://github.com/shitianchen01) | 在界面代码中加入早期输入校验 | [PR #1](https://github.com/mjctang/LinkLib/pull/1) |
| [miles132](https://github.com/miles132) | 编写使用说明，统一学号、书号和日期校验，检查借还先后顺序并编写测试 | [PR #2](https://github.com/mjctang/LinkLib/pull/2) |

## 看懂代码

| 文件 | 负责的内容 |
| --- | --- |
| [main.cpp](LinkLib/src/main.cpp) | 定位程序目录，启动窗口 |
| [app.cpp](LinkLib/src/app.cpp) | 页面、表单、快捷键和操作提示 |
| [store.h](LinkLib/src/store.h) 和 [store.cpp](LinkLib/src/store.cpp) | 书目与借阅的游标式单链表、分段索引、借还和 CSV 读写 |
| [validation.h](LinkLib/src/validation.h) | 将输入解析为有效编号或日期，失败时保留原值 |
| [tests/](LinkLib/tests/) | 学号、书号和日期的边界测试 |

「书目」表格的最后两列显示当前节点和后继节点的下标。改变排序后，可以观察单链表如何通过修改 `next` 重新连接节点。

更多操作、数据结构和编译说明见 [使用手册](LinkLib/README.md)。项目采用 [MIT 许可证](LICENSE)。
