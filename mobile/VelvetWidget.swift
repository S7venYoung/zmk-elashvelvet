import WidgetKit
import SwiftUI

struct VelvetSnapshot: Codable {
    var model: String
    var today: Int
    var leftPct: Int
    var rightPct: Int
    var week: [Int]
    var days: [String]
    var leftBat: Int
    var rightBat: Int
    var leftChg: Bool
    var rightChg: Bool
    var updated: String

    static let placeholder = VelvetSnapshot(
        model: "Velvet 46",
        today: 3842,
        leftPct: 52,
        rightPct: 48,
        week: [2410, 3120, 2890, 4210, 3650, 1980, 3842],
        days: ["一", "二", "三", "四", "五", "六", "日"],
        leftBat: 82,
        rightBat: 76,
        leftChg: false,
        rightChg: false,
        updated: "刚刚同步"
    )

    private static func sharedFileURL() -> URL? {
        var groups: [String] = []
        if let provURL = Bundle.main.url(forResource: "embedded", withExtension: "mobileprovision"),
           let data = try? Data(contentsOf: provURL),
           let text = String(data: data, encoding: .isoLatin1),
           let start = text.range(of: "<?xml"),
           let end = text.range(of: "</plist>") {
            let plistStr = String(text[start.lowerBound..<end.upperBound])
            if let plistData = plistStr.data(using: .utf8),
               let plist = try? PropertyListSerialization.propertyList(from: plistData, format: nil) as? [String: Any],
               let ent = plist["Entitlements"] as? [String: Any],
               let arr = ent["com.apple.security.application-groups"] as? [String] {
                groups.append(contentsOf: arr)
            }
        }
        let bid = (Bundle.main.bundleIdentifier ?? "xyz.velvetstudio.link")
            .replacingOccurrences(of: ".VelvetWidget", with: "")
        groups.append("group.\(bid)")
        groups.append("group.xyz.velvetstudio.link")
        for g in groups {
            if let dir = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: g) {
                return dir.appendingPathComponent("velvet-widget.json")
            }
        }
        return nil
    }

    static func load() -> VelvetSnapshot {
        if let url = sharedFileURL(),
           let data = try? Data(contentsOf: url),
           let decoded = try? JSONDecoder().decode(VelvetSnapshot.self, from: data) {
            return decoded
        }
        if let defaults = UserDefaults(suiteName: "group.xyz.velvetstudio.link"),
           let data = defaults.data(forKey: "velvet.widget.v1"),
           let decoded = try? JSONDecoder().decode(VelvetSnapshot.self, from: data) {
            return decoded
        }
        let hasGroup = sharedFileURL() != nil
        return VelvetSnapshot(
            model: "Velvet Link",
            today: 0,
            leftPct: 50,
            rightPct: 50,
            week: [0, 0, 0, 0, 0, 0, 0],
            days: ["一", "二", "三", "四", "五", "六", "日"],
            leftBat: -1,
            rightBat: -1,
            leftChg: false,
            rightChg: false,
            updated: hasGroup ? "打开 App 同步" : "需签名开启 App Group"
        )
    }
}

struct VelvetEntry: TimelineEntry {
    let date: Date
    let snap: VelvetSnapshot
}

struct VelvetProvider: TimelineProvider {
    func placeholder(in context: Context) -> VelvetEntry {
        VelvetEntry(date: Date(), snap: .placeholder)
    }
    func getSnapshot(in context: Context, completion: @escaping (VelvetEntry) -> Void) {
        completion(VelvetEntry(date: Date(), snap: context.isPreview ? .placeholder : .load()))
    }
    func getTimeline(in context: Context, completion: @escaping (Timeline<VelvetEntry>) -> Void) {
        let entry = VelvetEntry(date: Date(), snap: .load())
        let next = Calendar.current.date(byAdding: .minute, value: 30, to: Date()) ?? Date().addingTimeInterval(1800)
        completion(Timeline(entries: [entry], policy: .after(next)))
    }
}

private let accentOrange = Color(red: 0.988, green: 0.376, blue: 0.165)
private let softPeach = Color(red: 0.969, green: 0.710, blue: 0.612)
private let inkDark = Color(red: 0.145, green: 0.149, blue: 0.125)
private let mutedGray = Color(red: 0.55, green: 0.54, blue: 0.52)

extension View {
    @ViewBuilder
    func velvetCardBackground() -> some View {
        if #available(iOS 17.0, *) {
            self.containerBackground(Color(red: 0.98, green: 0.976, blue: 0.965), for: .widget)
        } else {
            self.padding(12).background(Color(red: 0.98, green: 0.976, blue: 0.965))
        }
    }
}

struct MiniWeekBars: View {
    let week: [Int]
    let days: [String]
    let showLabels: Bool

    var body: some View {
        let peak = max(1, week.max() ?? 1)
        HStack(alignment: .bottom, spacing: 6) {
            ForEach(0..<min(7, week.count), id: \.self) { i in
                VStack(spacing: 3) {
                    GeometryReader { geo in
                        let v = week[i]
                        let ratio = v > 0 ? max(0.12, CGFloat(v) / CGFloat(peak)) : 0.08
                        VStack {
                            Spacer(minLength: 0)
                            RoundedRectangle(cornerRadius: 3)
                                .fill(v == 0 ? Color.gray.opacity(0.22) : (i == week.count - 1 ? accentOrange : softPeach))
                                .frame(height: max(3, geo.size.height * ratio))
                        }
                    }
                    if showLabels, i < days.count {
                        Text(days[i])
                            .font(.system(size: 9, weight: .medium))
                            .foregroundColor(i == week.count - 1 ? accentOrange : mutedGray)
                    }
                }
            }
        }
    }
}

struct BalanceBar: View {
    let leftPct: Int
    let rightPct: Int

    var body: some View {
        VStack(spacing: 4) {
            GeometryReader { geo in
                let lw = max(4, geo.size.width * CGFloat(max(0, min(100, leftPct))) / 100.0)
                ZStack(alignment: .leading) {
                    Capsule().fill(inkDark)
                    Capsule().fill(accentOrange).frame(width: lw)
                }
            }
            .frame(height: 6)
            HStack {
                Text("左手 \(leftPct)%").font(.system(size: 10, weight: .semibold)).foregroundColor(accentOrange)
                Spacer()
                Text("右手 \(rightPct)%").font(.system(size: 10, weight: .semibold)).foregroundColor(inkDark)
            }
        }
    }
}

struct BatteryRow: View {
    let label: String
    let pct: Int
    let charging: Bool

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack {
                Text(label).font(.system(size: 11, weight: .semibold)).foregroundColor(inkDark)
                Spacer()
                Text(pct >= 0 ? "\(pct)%\(charging ? " ⚡" : "")" : "—")
                    .font(.system(size: 12, weight: .bold))
                    .foregroundColor(pct >= 0 && pct <= 20 ? .red : inkDark)
            }
            GeometryReader { geo in
                let fillW = pct >= 0 ? geo.size.width * CGFloat(min(100, pct)) / 100.0 : 0
                ZStack(alignment: .leading) {
                    Capsule().fill(Color.gray.opacity(0.2))
                    Capsule().fill(pct <= 20 ? Color.red : accentOrange).frame(width: fillW)
                }
            }
            .frame(height: 6)
        }
    }
}

/* 1. 按键统计卡片 (Small & Medium) */
struct VelvetStatsView: View {
    @Environment(\.widgetFamily) var family
    let entry: VelvetEntry

    var body: some View {
        let s = entry.snap
        VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text(s.model).font(.system(size: 11, weight: .semibold)).foregroundColor(mutedGray).lineLimit(1)
                Spacer()
                if family != .systemSmall {
                    Text(s.updated).font(.system(size: 10)).foregroundColor(mutedGray)
                }
            }
            HStack(alignment: .firstTextBaseline, spacing: 4) {
                Text("\(s.today)").font(.system(size: family == .systemSmall ? 24 : 28, weight: .bold, design: .rounded)).foregroundColor(inkDark)
                Text("次").font(.system(size: 11, weight: .medium)).foregroundColor(mutedGray)
            }
            MiniWeekBars(week: s.week, days: s.days, showLabels: family != .systemSmall)
                .frame(maxHeight: .infinity)
            BalanceBar(leftPct: s.leftPct, rightPct: s.rightPct)
        }
        .velvetCardBackground()
    }
}

/* 2. 双半电量卡片 (Small & Medium) */
struct VelvetBatteryView: View {
    @Environment(\.widgetFamily) var family
    let entry: VelvetEntry

    var body: some View {
        let s = entry.snap
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text(s.model).font(.system(size: 12, weight: .bold)).foregroundColor(inkDark).lineLimit(1)
                Spacer()
                Text(s.updated).font(.system(size: 10)).foregroundColor(mutedGray)
            }
            Spacer(minLength: 0)
            BatteryRow(label: "左手", pct: s.leftBat, charging: s.leftChg)
            BatteryRow(label: "右手", pct: s.rightBat, charging: s.rightChg)
            Spacer(minLength: 0)
        }
        .velvetCardBackground()
    }
}

/* 3. 综合看板 (Medium) */
struct VelvetOverviewView: View {
    let entry: VelvetEntry

    var body: some View {
        let s = entry.snap
        HStack(spacing: 14) {
            VStack(alignment: .leading, spacing: 6) {
                Text(s.model).font(.system(size: 12, weight: .bold)).foregroundColor(inkDark).lineLimit(1)
                HStack(alignment: .firstTextBaseline, spacing: 3) {
                    Text("\(s.today)").font(.system(size: 26, weight: .bold, design: .rounded)).foregroundColor(accentOrange)
                    Text("今日").font(.system(size: 10, weight: .medium)).foregroundColor(mutedGray)
                }
                MiniWeekBars(week: s.week, days: s.days, showLabels: true)
                    .frame(maxHeight: .infinity)
            }
            .frame(maxWidth: .infinity)

            VStack(alignment: .leading, spacing: 8) {
                BatteryRow(label: "左手", pct: s.leftBat, charging: s.leftChg)
                BatteryRow(label: "右手", pct: s.rightBat, charging: s.rightChg)
                Spacer(minLength: 0)
                BalanceBar(leftPct: s.leftPct, rightPct: s.rightPct)
                Text(s.updated).font(.system(size: 9)).foregroundColor(mutedGray)
            }
            .frame(maxWidth: .infinity)
        }
        .velvetCardBackground()
    }
}

struct VelvetStatsWidget: Widget {
    let kind = "VelvetStatsWidget"
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: kind, provider: VelvetProvider()) { entry in
            VelvetStatsView(entry: entry)
        }
        .configurationDisplayName("按键统计")
        .description("显示今日按键数、近 7 天趋势柱状图与左右手占比。")
        .supportedFamilies([.systemSmall, .systemMedium])
    }
}

struct VelvetBatteryWidget: Widget {
    let kind = "VelvetBatteryWidget"
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: kind, provider: VelvetProvider()) { entry in
            VelvetBatteryView(entry: entry)
        }
        .configurationDisplayName("双半电量")
        .description("显示当前键盘的左手与右手电量百分比与进度条。")
        .supportedFamilies([.systemSmall, .systemMedium])
    }
}

struct VelvetOverviewWidget: Widget {
    let kind = "VelvetOverviewWidget"
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: kind, provider: VelvetProvider()) { entry in
            VelvetOverviewView(entry: entry)
        }
        .configurationDisplayName("综合看板")
        .description("同屏展示今日按键趋势、左右手占比与双半电量。")
        .supportedFamilies([.systemMedium])
    }
}

@main
struct VelvetWidgetBundle: WidgetBundle {
    var body: some Widget {
        VelvetStatsWidget()
        VelvetBatteryWidget()
        VelvetOverviewWidget()
    }
}
