"""Independent solar position: low-precision formulas of the Astronomical Almanac (mean longitude, mean anomaly, ecliptic longitude,
obliquity, right ascension, declination, Greenwich mean sidereal time). Returns declination, equation of time, hour angle, elevation, azimuth (deg)."""
import math

def days_from_civil(y, m, d):
    y -= m <= 2
    era = (y if y >= 0 else y - 399) // 400
    yoe = y - era * 400
    doy = (153 * (m + (-3 if m > 2 else 9)) + 2) // 5 + d - 1
    doe = yoe * 365 + yoe // 4 - yoe // 100 + doy
    return era * 146097 + doe - 719468

def sun(y, m, d, clock, utc_off, lat, lon):
    ut = clock - utc_off
    jd = days_from_civil(y, m, d) + 2440587.5 + ut / 24.0
    n = jd - 2451545.0
    L = (280.460 + 0.9856474 * n) % 360.0
    g = math.radians((357.528 + 0.9856003 * n) % 360.0)
    lam = math.radians(L + 1.915 * math.sin(g) + 0.020 * math.sin(2 * g))
    eps = math.radians(23.439 - 0.0000004 * n)
    ra = math.atan2(math.cos(eps) * math.sin(lam), math.cos(lam))
    dec = math.asin(math.sin(eps) * math.sin(lam))
    gmst = (280.46061837 + 360.98564736629 * n) % 360.0
    ha = math.radians(gmst + lon) - ra
    ha = math.atan2(math.sin(ha), math.cos(ha))
    la = math.radians(lat)
    sin_el = math.sin(la) * math.sin(dec) + math.cos(la) * math.cos(dec) * math.cos(ha)
    el = math.degrees(math.asin(max(-1.0, min(1.0, sin_el))))
    # azimuth clockwise from north
    az = math.degrees(math.atan2(-math.cos(dec) * math.sin(ha), math.sin(dec) * math.cos(la) - math.cos(dec) * math.sin(la) * math.cos(ha))) % 360.0
    e = (L - math.degrees(ra)) % 360.0
    if e > 180: e -= 360
    return dict(dec=math.degrees(dec), eot=4.0 * e, ha=math.degrees(ha), el=el, az=az)


def noaa(y, m, d, clock, utc_off, lat, lon):
    """The published low-accuracy series (Meeus, Astronomical Algorithms ch. 25, as in the NOAA solar calculator), written from the
    published equations with its own Julian day (days since the Unix epoch). Gives declination, equation of time (minutes), hour angle,
    elevation and azimuth from north (degrees)."""
    jd = days_from_civil(y, m, d) + 2440587.5 + (clock - utc_off) / 24.0
    t = (jd - 2451545.0) / 36525.0
    l0 = 280.46646 + t * (36000.76983 + 0.0003032 * t)
    mm = math.radians(357.52911 + t * (35999.05029 - 0.0001537 * t))
    c = math.sin(mm) * (1.914602 - t * (0.004817 + 0.000014 * t)) + math.sin(2 * mm) * (0.019993 - 0.000101 * t) + math.sin(3 * mm) * 0.000289
    om = math.radians(125.04 - 1934.136 * t)
    lam = math.radians(l0 + c - 0.00569 - 0.00478 * math.sin(om))
    eps0 = 23.0 + (26.0 + (21.448 - t * (46.815 + t * (0.00059 - t * 0.001813))) / 60.0) / 60.0
    eps = math.radians(eps0 + 0.00256 * math.cos(om))
    ra = math.atan2(math.cos(eps) * math.sin(lam), math.cos(lam))
    dec = math.asin(math.sin(eps) * math.sin(lam))
    gmst = 280.46061837 + 360.98564736629 * (jd - 2451545.0) + 0.000387933 * t * t - t * t * t / 38710000.0
    ha = math.radians(gmst + lon) - ra
    ha = math.atan2(math.sin(ha), math.cos(ha))
    la = math.radians(lat)
    sin_el = math.sin(la) * math.sin(dec) + math.cos(la) * math.cos(dec) * math.cos(ha)
    el = math.degrees(math.asin(max(-1.0, min(1.0, sin_el))))
    az = math.degrees(math.atan2(-math.cos(dec) * math.sin(ha), math.sin(dec) * math.cos(la) - math.cos(dec) * math.sin(la) * math.cos(ha))) % 360.0
    e = (l0 - 0.0057183 - math.degrees(ra)) % 360.0
    if e > 180.0:
        e -= 360.0
    return dict(dec=math.degrees(dec), eot=4.0 * e, ha=math.degrees(ha), el=el, az=az)
