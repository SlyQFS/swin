#include <QDir>
#include <QFile>
#include <QMap>
#include <numeric>
static QByteArray readFile(QString p) {
  QFile f(p);
  if (!f.open(QIODevice::ReadOnly))
    return {};
  return f.readAll().trimmed();
}
struct Gpu {
  QString dev, hw;
  QByteArray pci;
  std::vector<double> busy, power, freq;
  double gfxStart = -1;
  Gpu() {
    QDir cards("/sys/class/drm");
    for (auto card : cards.entryList({"card[0-9]"}, QDir::Dirs)) {
      auto d = cards.filePath(card + "/device");
      if (readFile(d + "/device") != "0x7550")
        continue;
      dev = d;
      pci = QDir(d).canonicalPath().section('/', -1).toLatin1();
      QDir h(dev + "/hwmon");
      hw = h.filePath(h.entryList({"hwmon*"}, QDir::Dirs).value(0));
    }
    if (!dev.isEmpty())
      gfxStart = gfx();
  }
  double gfx() {
    QMap<QByteArray, double> engines;
    QDir dir("/proc/self/fdinfo");
    for (auto name : dir.entryList(QDir::Files)) {
      auto data = readFile(dir.filePath(name));
      if (!data.contains(pci))
        continue;
      QByteArray id;
      double ns = -1;
      for (auto line : data.split('\n')) {
        if (line.startsWith("drm-client-id:"))
          id = line.split(':').last().trimmed();
        if (line.startsWith("drm-engine-gfx:"))
          ns =
              line.split(':').last().simplified().split(' ').first().toDouble();
      }
      if (!id.isEmpty() && ns >= 0)
        engines[id] = ns;
    }
    if (engines.isEmpty())
      return -1;
    return std::accumulate(engines.begin(), engines.end(), 0.) / 1e6;
  }
  void sample() {
    if (dev.isEmpty())
      return;
    auto append = [](auto &v, QString p, double scale) {
      bool ok;
      auto n = readFile(p).toDouble(&ok);
      if (ok)
        v.push_back(n / scale);
    };
    append(busy, dev + "/gpu_busy_percent", 1);
    append(power, hw + "/power1_average", 1e6);
    append(freq, hw + "/freq1_input", 1e6);
  }
  void report() {
    auto end = gfx();
    fprintf(stderr, "TEST GPU %s samples=%zu gfx-ms=%.2f", pci.constData(),
            busy.size(),
            end >= gfxStart && gfxStart >= 0 ? end - gfxStart : -1.);
    auto stats = [](auto v, const char *unit) {
      if (v.empty())
        return;
      std::sort(v.begin(), v.end());
      fprintf(stderr, " %s(avg/p95)=%.2f/%.2f", unit,
              std::accumulate(v.begin(), v.end(), 0.) / v.size(),
              v[v.size() * 95 / 100]);
    };
    stats(busy, "busy%");
    stats(power, "W");
    stats(freq, "MHz");
    fprintf(stderr, "\n");
  }
};
