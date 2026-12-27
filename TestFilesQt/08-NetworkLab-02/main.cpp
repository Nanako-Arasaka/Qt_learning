#include <QCoreApplication>       // 控制台应用对象与事件循环
#include <QNetworkAccessManager>  // 网络请求总管
#include <QNetworkRequest>        // 请求配置（URL、头、超时）
#include <QNetworkReply>          // 响应对象（继承 QIODevice 和 QObject）
#include <QUrl>                   // URL 类型
#include <QTimer>                 // 心跳定时器
#include <QDebug>                 // qDebug / qWarning 日志
#include <QByteArray>             // 响应字节数组
#include <QString>                // 字符串
#include <QVariant>               // attribute() 返回值类型

// ============================================================
// NetworkLab-02 的程序入口：控制台异步网络请求与心跳定时器演示
//
// 要点：
// 1. 请求发出后 main 继续运行，心跳定时器证明事件循环没有被阻塞。
// 2. finished 信号覆盖成功、失败、超时与取消四种收尾路径。
// ============================================================

int main(int argc, char *argv[]) {
    // 1. 创建 QCoreApplication：
    // 控制台程序也有事件循环，异步网络、定时器都依赖它运转。
    QCoreApplication app(argc, argv);

    // 2. 创建网络管理器（栈对象，生命周期覆盖整个 main）。
    // 实际项目中通常作为窗口/类的成员长期复用，
    // 因为 QNetworkAccessManager 内部会管理连接池和 cookie 等。
    QNetworkAccessManager manager;

    // 3. 心跳定时器：每 200ms 打印一次。
    // 目的：证明网络请求发出后函数立即返回，
    // 等待响应期间事件循环仍在运行，没有被阻塞。
    QTimer heartbeat;
    QObject::connect(&heartbeat, &QTimer::timeout, []() {
        qDebug() << "[心跳] 事件循环仍在运行...";
    });
    heartbeat.start(200);

    // 4. 构造请求：
    // 使用公开占位 JSON 接口，返回单个 todo 对象。
    QNetworkRequest req(QUrl("https://jsonplaceholder.typicode.com/todos/1"));

    // GET 请求没有请求体，设置 Accept 头表示期望 JSON 响应；
    // 比设置 Content-Type 更符合 HTTP 语义。
    req.setRawHeader("Accept", "application/json");

    // 传输超时：5 秒内未完成则视为超时。
    // Qt 5.15+ / Qt 6 可用；超时后 finished 仍会触发，
    // error() 会返回超时相关错误。
    req.setTransferTimeout(5000);

    qDebug() << "[请求] 发起 GET，函数将立即返回...";

    // 5. 发起 GET：立即返回 QNetworkReply*，此时数据尚未到达。
    // reply 的 parent 会被设置为 manager，
    // 因此 manager 析构时会自动回收 reply；这里仍显式 deleteLater 是良好习惯。
    QNetworkReply *reply = manager.get(req);

    // 6. 连接 finished：无论成功、失败、超时、取消，最终都会触发。
    // 第三个参数 &app 是 context 上下文对象：
    // app 销毁时连接自动断开，避免悬空回调。
    QObject::connect(reply, &QNetworkReply::finished, &app, [reply]() {
        qDebug() << "[完成] finished 信号触发";

        // 读取响应体（字节数组）。
        // 必须在 deleteLater 之前读取，否则 reply 释放后无法访问。
        const QByteArray data = reply->readAll();
        qDebug() << "[数据] 长度:" << data.size()
                 << "前缀片段:" << data.left(120);

        // 读取 HTTP 状态码。
        // 若请求未到达 HTTP 层（DNS 失败、连接失败、TLS 失败、超时等），
        // 该属性通常无效，toInt() 得到 0。
        const int httpStatus = reply->attribute(
                                        QNetworkRequest::HttpStatusCodeAttribute)
                                   .toInt();

        // 判断传输层错误 + HTTP 业务状态：
        // - reply->error() != NoError 覆盖断网、超时、SSL 失败等；
        // - httpStatus >= 400 覆盖 HTTP 4xx/5xx。
        if (reply->error() != QNetworkReply::NoError || httpStatus >= 400) {
            qWarning() << "[失败] 网络错误:" << reply->errorString()
                << "HTTP 状态:" << httpStatus;
        } else {
            qDebug() << "[成功] HTTP 状态:" << httpStatus;
        }

        // 7. 释放 Reply，避免泄漏。
        // 因为 reply 的 parent 是 manager，实际上 manager 析构时也会兜底删除；
        // 但显式 deleteLater 更符合工程习惯。
        // 注意：这里紧接着 quit() 退出事件循环，延迟删除事件可能来不及执行，
        // 最终由 manager 析构清理，依然安全。
        reply->deleteLater();

        // 8. 演示结束，退出事件循环。
        QCoreApplication::quit();
    });

    // 9. 进入主事件循环。
    // 如果网络不可达，5 秒超时后 finished 也会触发并退出。
    return app.exec();
}