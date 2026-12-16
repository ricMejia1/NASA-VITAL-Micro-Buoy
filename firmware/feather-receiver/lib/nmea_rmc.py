"""Minimal RMC validation for the bench receiver; no estimated positions."""

def parse_rmc(sentence):
    if not isinstance(sentence, str) or len(sentence) > 96 or not sentence.startswith('$'):
        raise ValueError('Invalid NMEA sentence')
    body, separator, checksum = sentence[1:].partition('*')
    if not separator or len(checksum) != 2:
        raise ValueError('Missing checksum')
    try:
        expected = int(checksum, 16)
    except ValueError:
        raise ValueError('Invalid checksum')
    value = 0
    for character in body:
        value ^= ord(character)
    if value != expected:
        raise ValueError('Checksum mismatch')
    fields = body.split(',')
    if fields[0] not in ('GPRMC', 'GNRMC') or len(fields) < 10:
        raise ValueError('Not a complete RMC sentence')
    if fields[2] == 'V':
        return {'fix': False, 'lat': None, 'lon': None}
    if fields[2] != 'A':
        raise ValueError('Invalid RMC status')
    def coordinate(text, hemisphere, degrees, limit):
        if len(text) < degrees + 2 or not text[:degrees].isdigit():
            raise ValueError('Invalid coordinate')
        angle = int(text[:degrees])
        minute = float(text[degrees:])
        if not 0 <= minute < 60 or angle > limit or (angle == limit and minute != 0):
            raise ValueError('Coordinate out of range')
        if hemisphere not in (('N', 'S') if degrees == 2 else ('E', 'W')):
            raise ValueError('Invalid hemisphere')
        decimal = angle + minute / 60.0
        return -decimal if hemisphere in ('S', 'W') else decimal
    return {'fix': True, 'lat': coordinate(fields[3], fields[4], 2, 90),
            'lon': coordinate(fields[5], fields[6], 3, 180)}
