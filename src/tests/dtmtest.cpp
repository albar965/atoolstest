/*****************************************************************************
* Copyright 2015-2026 Alexander Barthel alex@littlenavmap.org
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program.  If not, see <http://www.gnu.org/licenses/>.
*****************************************************************************/

#include "dtmtest.h"

#include "fs/common/globereader.h"
#include "geo/pos.h"
#include "geo/linestring.h"
#include "geo/rect.h"
#include "geo/calculations.h"

// Look for several paths
static QStringList TEST_DATA({
  "Global Land One-kilometer Base Elevation (GLOBE)/all10",
  "../Global Land One-kilometer Base Elevation (GLOBE)/all10",
  "../../Global Land One-kilometer Base Elevation (GLOBE)/all10"
});

using atools::fs::common::GlobeReader;
using atools::geo::Pos;
using atools::geo::LineString;

DtmTest::DtmTest()
{

}

void DtmTest::runtest(int argc, char *argv[])
{
  DtmTest tst;
  QTest::qExec(&tst, argc, argv);
}

void DtmTest::initTestCase()
{
}

void DtmTest::cleanupTestCase()
{
}

void DtmTest::testOpen()
{
  for(const QString& path : std::as_const(TEST_DATA))
  {
    QFileInfo fi(path);
    if(fi.exists() && fi.isDir())
    {
      globeDataPath = path;
      // qInfo() << "Using GLOBE data at" << globeDataPath;
      break;
    }
  }
  QCOMPARE(globeDataPath.isEmpty(), false);

  GlobeReader reader(globeDataPath);

  QCOMPARE(reader.collectFileNames(), true);
}

void DtmTest::testElevation_data()
{
  QTest::addColumn<Pos>("pos");
  QTest::addColumn<float>("elevation");

  QTest::newRow("Metzada") << Pos(35.3917, 31.3317) << -384.f;
  QTest::newRow("Atlantic") << Pos(0.f, 0.f) << atools::fs::common::ELEVATION_OCEAN;
  QTest::newRow("Frankfurt") << Pos(8.5704f, 50.0333f) << 104.f;
  QTest::newRow("Mount Everest") << Pos(86.925278, 27.988056) << 8752.f;
}

void DtmTest::testElevationGridRandom()
{
  if(globeDataPath.isEmpty())
    testOpen();

  GlobeReader reader(globeDataPath);
  reader.collectFileNames();
  reader.setCacheMaxBytes(1'900'000'000);

  atools::geo::LineString positions;

  for(int lonx = -170; lonx <= 170; lonx++)
  {
    for(int laty = -80; laty <= 80; laty++)
      positions.append(atools::geo::Pos(static_cast<float>(lonx), static_cast<float>(laty)));
  }

  std::random_device rd;
  std::mt19937 g(rd());
  std::shuffle(positions.begin(), positions.end(), g);

  for(const atools::geo::Pos& pos : positions)
    QVERIFY(reader.getElevation(pos) != atools::fs::common::ELEVATION_INVALID);
}

void DtmTest::testElevation()
{
  if(globeDataPath.isEmpty())
    testOpen();

  GlobeReader reader(globeDataPath);
  reader.collectFileNames();

  QFETCH(Pos, pos);
  QFETCH(float, elevation);

  QCOMPARE(reader.getElevation(pos), elevation);
}

void DtmTest::testElevationLine_data()
{
  QTest::addColumn<LineString>("line");
  QTest::addColumn<float>("minelevation");
  QTest::addColumn<float>("maxelevation");

  QTest::newRow("Frankfurt - Mount Everest")
    << LineString(Pos(8.5704f, 50.0333f), Pos(86.925278, 27.988056)) << -42.f << 8752.f;

  QTest::newRow("Frankfurt - Ushuaia")
    << LineString(Pos(8.5704f, 50.0333f), Pos(68.2842, -54.8380)) << atools::fs::common::ELEVATION_OCEAN << 2865.f;

  QTest::newRow("LGAV - KLAX")
    << LineString(Pos(23.9445, 37.9366), Pos(-118.4070, 33.9424)) << atools::fs::common::ELEVATION_OCEAN << 3459.f;
}

void DtmTest::testElevationLine()
{
  if(globeDataPath.isEmpty())
    testOpen();

  GlobeReader reader(globeDataPath);
  reader.collectFileNames();
  LineString elevations;

  QFETCH(LineString, line);
  QFETCH(float, minelevation);
  QFETCH(float, maxelevation);

  QElapsedTimer tmr;
  tmr.start();
  reader.getElevations(elevations, line);
  qDebug() << tmr.elapsed();

  qDebug() << "Num points" << elevations.size();
  float min = std::numeric_limits<float>::max(), max = std::numeric_limits<float>::min();
  for(const Pos& p : std::as_const(elevations))
  {
    if(p.getAltitude() < min)
      min = p.getAltitude();

    if(p.getAltitude() > max)
      max = p.getAltitude();
  }

  QCOMPARE(min, minelevation);
  QCOMPARE(max, maxelevation);
}

void DtmTest::addData(const atools::geo::Pos& pos, qint64 fileOffset, int fileIndex)
{
  QTest::newRow(qPrintable(pos.toString())) << pos << fileOffset << fileIndex;
}

void DtmTest::testFilePos_data()
{
  QTest::addColumn<Pos>("filepos");
  QTest::addColumn<qint64>("fileoffset");
  QTest::addColumn<int>("fileindex");

  addData(Pos(-180.f, -90.f), 0, 0);
  addData(Pos(180.f, 90.f), 0, 0);
  addData(Pos(179.99996f, 90.f), GlobeReader::TILE_COLUMNS * 2 - 2, 3);
  addData(Pos(89.999996f, -50.00001f), 10800 * 2 - 2, 14);
  addData(Pos(179.999996f, -89.999f), GlobeReader::FILE_SIZE_SMALL - GlobeReader::TILE_COLUMNS * 2, 12);
  addData(Pos(89.999996f, -0.00001f), 10800 * 2 - 2, 10);
  addData(Pos(89.999996f, 50.00001f), GlobeReader::FILE_SIZE_SMALL - 2, 2);
  addData(Pos(89.999996f, 0.00001f), GlobeReader::FILE_SIZE_LARGE - 2, 6);
  addData(Pos(89.999996f, -0.00001f), 10800 * 2 - 2, 10);
  addData(Pos(-135.f, 90.f), 10800, 0);
  addData(Pos(-180.f, 90.f), 0, 0);
  addData(Pos(0.f, 0.f), 0, 10);
  addData(Pos(45.f, 0.f), 10800, 10);

}

void DtmTest::testFilePos()
{
  if(globeDataPath.isEmpty())
    testOpen();

  GlobeReader reader(globeDataPath);
  reader.collectFileNames();

  int fileIndexResult;

  QFETCH(Pos, filepos);
  QFETCH(qint64, fileoffset);
  QFETCH(int, fileindex);

  QCOMPARE(reader.calcFileOffsetTest(filepos.getLonX(), filepos.getLatY(), fileIndexResult), fileoffset);
  QCOMPARE(fileIndexResult, fileindex);
}
