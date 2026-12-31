
import WebKit
import WidgetKit

// One Capacitor instance owns BLE and the draft across all system tabs.
final class VelvetTabs: UITabBarController, WKScriptMessageHandler {
    private let host = CAPBridgeViewController()
    private let periods = UISegmentedControl(items: ["7 天", "30 天", "90 天"])
    private let names = ["home","stats","studio","device"]

    override func viewDidLoad() {
        super.viewDidLoad()
        view.tintColor = UIColor.systemOrange
        overrideUserInterfaceStyle = .light
        periods.selectedSegmentIndex = 0
        periods.addTarget(self, action: #selector(changePeriod), for: .valueChanged)
        host.loadViewIfNeeded()
        host.webView?.configuration.userContentController.add(self, name: "velvetPage")
        host.webView?.configuration.userContentController.add(self, name: "velvetWidget")
        let labels = ["键盘","统计","Studio","设备"]
        let icons = ["keyboard","chart.bar","paintpalette","slider.horizontal.3"]
        viewControllers = labels.indices.map { i in
            let screen = VelvetScreen()
            screen.tabBarItem = UITabBarItem(title: labels[i], image: UIImage(systemName: icons[i]), tag: i)
            screen.showContent = { [weak self] target in self?.mount(target, i) }
            return screen
        }
    }
    private func mount(_ target: UIViewController, _ index: Int) {
        if host.parent === target { return }
        if host.parent != nil {
            host.willMove(toParent: nil)
            host.view.removeFromSuperview()
            host.removeFromParent()
        }
        periods.removeFromSuperview()
        target.view.backgroundColor = .systemGroupedBackground
        let safe = target.view.safeAreaLayoutGuide
        var top = safe.topAnchor
        if index == 1 {
            target.view.addSubview(periods)
            periods.translatesAutoresizingMaskIntoConstraints = false
            NSLayoutConstraint.activate([
                periods.leadingAnchor.constraint(equalTo: safe.leadingAnchor,constant:16),
                periods.trailingAnchor.constraint(equalTo: safe.trailingAnchor,constant:-16),
                periods.topAnchor.constraint(equalTo: top,constant:6)
            ])
            top = periods.bottomAnchor
        }
        target.addChild(host)
        target.view.addSubview(host.view)
        host.view.translatesAutoresizingMaskIntoConstraints = false
        NSLayoutConstraint.activate([
            host.view.topAnchor.constraint(equalTo:top),
            host.view.leadingAnchor.constraint(equalTo:safe.leadingAnchor),
            host.view.trailingAnchor.constraint(equalTo:safe.trailingAnchor),
            host.view.bottomAnchor.constraint(equalTo:safe.bottomAnchor)
        ])
        host.didMove(toParent:target)
        let command = "window.nativePage?.(\(index),\(periods.selectedSegmentIndex))"
        host.webView?.evaluateJavaScript(command) { [weak self] _, _ in
            guard let self = self, self.selectedIndex == index, !UIAccessibility.isReduceMotionEnabled,
                  let content = self.host.webView else { return }
            // UITabBarController owns tab selection. Only fade the shared canvas.
            content.alpha = 0.65
            UIView.animate(withDuration:0.18,delay:0,options:[.allowUserInteraction,.beginFromCurrentState,.curveEaseOut]) {
                content.alpha = 1
            }
        }
    }
    @objc private func changePeriod() {
        host.webView?.evaluateJavaScript("window.nativePage?.(1,\(periods.selectedSegmentIndex))",completionHandler:nil)
    }
    func userContentController(_ userContentController: WKUserContentController, didReceive message: WKScriptMessage) {
        guard message.frameInfo.isMainFrame else { return }
        if message.name == "velvetWidget" {
            guard JSONSerialization.isValidJSONObject(message.body),
                  let data = try? JSONSerialization.data(withJSONObject: message.body, options: []) else { return }
            UserDefaults(suiteName: "group.xyz.velvetstudio.link")?.set(data, forKey: "velvet.widget.v1")
            if #available(iOS 14.0, *) {
                WidgetCenter.shared.reloadAllTimelines()
            }
            return
        }
        guard let i = message.body as? Int, names.indices.contains(i) else { return }
        selectedIndex = i
    }
}
final class VelvetScreen: UIViewController {
    var showContent: ((UIViewController)->Void)?
    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)
        showContent?(self)
    }
}
