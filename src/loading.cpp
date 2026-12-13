#include "loading.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "common/shader_source.hpp"

namespace sushi {

    namespace {

        constexpr int kAtlasW = 256;
        constexpr int kAtlasH = 192;
        constexpr float kCellW = 16.0f;
        constexpr float kCellH = 32.0f;
        constexpr float kGlyphAdvance = 13.25f;

        constexpr const char* kAtlasB64 =
        "/wD/AP8ApgABCgFwHwABfwEwBAABHwGwPwABfwGwBQABbwGAAU8BkA0AAQoBcAQAASsB/gFwBgABGAHfAdcGAAFfAYAGAAEBAfwF"
        "AAEIAfQHAAEPATAoAAG/AVAMAAF/AbAFAAFvAYABTwGQBQABjwEwAS8BgAQAAQoBcAMAAQEB6gETAegGAAHfAv8BYAUAAV8BgAYA"
        "AQkB9AUAAQEB/QcAAQ8BMCcAAQIB/Q0AAX8BsAUAAW8BgAFPAZAFAAHOAQABfwFAAwABGQHfAfwBggIAAQcB8AEAAX8BEAQAAQUB"
        "/gEwAScBUAUAAV8BgAYAAQ8B4AYAAa8BMAQAAQwBUAEPATABPAEgJQABCgH2DQABfwGwBQABbwGAAU8BkAQAAQEB+gEAAb8DAAEC"
        "Ae8D/wIAAQkB0AEAAU8BIAQAAQcB9wgAAV8BgAYAAW8BgAYAAU8BoAQAAQYB7AE/AVoB+AEQBAABTwGAHwABHwHgDQABfwGwBQAB"
        "bwGAAU8BkAQAAQUB9QEAAfsDAAELAfsBKgFyAWwCAAEHAfABAAF/BQABBAH5CAABXwGABgABvwFABgABDwHwBQABBgHvAfgBEAUA"
        "AU8BgB8AAZ8BcA0AAX8BsAUAAW8BgAFPAZADAAHPBf8BMAEAAQ4B8QEKAXADAAEBAeoBEwHoAQABAQFyAwAB/wEQBwABXwGABgAB"
        "/wcAAQwB8wUAAQYB7wH4ARAFAAFPAYAeAAEBAf8BEA0AAX8BsAwAAc8F/wEwAQABDgHxAQoBcAQAASsB/gGAAQQBrwGzAwABrwHA"
        "DgABAwH9BwABCQH3BAABBQHcAT8BWgH4BQABTwGAHgABCAH4DgABbwGwDQABDwGgAQoB8AMAAQkB+gEaAXAGAAEoAe0BcQMAAQkB"
        "/QH5DgABBAH8BwABCAH4BAABDAFQAQ8BMAE8ASAEAAFPAYAeAAEOAfEOAAFvAaANAAFfAWABDwGwBAABvwH/AccBIAQAAWwB6QEw"
        "BAABfwFwAc8BcAEAAd4LAAEGAfsHAAEHAfoGAAEPATAEAAX/AfQcAAF/AZAOAAFfAZANAAGvARABTwFgBAABBAGeAf8B+QMAAa8B"
        "tQEAAV0B/AEwAQABAQH8AQABHQH1AQAB3AsAAQYB+wcAAQcB+gYAAQ8BMAQABf8B9AsAAS8C/wFgDQAB7wEgDgABTwGACwABDwX/"
        "AfAEAAEKAXMBzwGAAgABUQEAAQQB9QEHAfMBAAEEAfgBAAECAf8BMAH5CwABBAH8BwABCAH4DgABTwGADQABLwL/AWAMAAEGAfoc"
        "AAEPBf8B8AQAAQoBcAEvAeAEAAEMAaABAAHLAQABBQH5AgABTwHoAfQLAAEDAf0HAAEJAfcOAAFPAYAdAAENAfMdAAEFAfUBAAH7"
        "BgABCgFwAS8B4AQAAQ4BgAEAAZ0BAAEDAf8BIAEAAQYB/wGwDAAB/wEQBgABDQHzDgABTwGAHQABXwGwDwABfwGwDAABCgHxAQQB"
        "9wQAAQwBcgEKAXMBzwGwBAABDAGgAQABywIAAc8B5gEQATkB/wGQDAABvwFABgABDwHwDgABTwGABgABnwHxDgABzwHwBQABzwFA"
        "DwABfwGwDAABDgHAAQgB8gQAAQ8D/wH+ASAEAAEFAfUBBwHzAgABLQP/Aa4B8wwAAW8BgAYAAV8BoA4AAU8BgAYAAZ8B8Q4AAc8B"
        "8AQAAQQB/BAAAX8BsAwAAT8BgAENAeAEAAECAXsB7wH8AYAGAAFdAf0BQAMAAY0B/wHFAQYB/AwAAQ8B4AYAAa8BMBYAAb8B0A4A"
        "Ac8B8AQAAQsB9SgAAQoBcB4AAQkB9AUAAQEB/RcAAf8BUBQAAT8B0CgAAQoBcB4AAQEB/AUAAQgB9BYAAQQB/BUAAa8BYCgAAQoB"
        "cB8AAX8BQAQAAR8BsBYAAQgB9P8A/wD/AP8A/wD/AKQAAQgB3wHpARAEAAE4Ac8B9gQAAQQBnQHvAdgBEAMAAQMBjAHvAdgBEAYA"
        "Ac8B8QMAAQwD/wH1BAABAwGuAf4BgQMAAY8E/wGQAwABKgHvAesBQAQAAUsB7wHpARAsAAFaAd8B6wFABAABzwL/AeIDAAEFAv8B"
        "9gQAAT8D/wHiAwABDwP/AeIFAAEGAf8B8QMAAQwD/wH1BAABfwL/AfoDAAGPBP8BUAIAAQQD/wH3AwABBwP/AeIrAAEGA/8B9wMA"
        "AQgB/gFAAS0B+wMAAQUBxwE7AfYEAAE8AWMBEAFOAf0DAAEMAXMBEAFNAfwFAAEfAZ8B8QMAAQwB8wYAAQQB/wGSAQEBaAYAAQEB"
        "/wMAAQ0B/AEwASoB/wEgAgABLwH5ASABPAH7KwABBQGlASABKwH/AwABDgH2AQABAgH/ASAEAAELAfYHAAEEAf8BIAUAAQIB/wEQ"
        "BAABvQEvAfEDAAEMAfMGAAEMAfkJAAEGAfkDAAEvAfICAAHvAWACAAF/AdABAAEBAe8BIC0AAQEB/wEgAgABPwHwAgABzwFwBAAB"
        "CwH2CAAB/wEwBgAB/wEgAwABBQH0AR8B8QMAAQwB8wYAAS8B8QkAAQ0B8wMAAS8B8AIAAb8BYAIAAZ8BkAIAAb8BYBYAAQQBpAoA"
        "AcUKAAEEAf4DAAFvAcACAAGPAaAEAAELAfYHAAEBAf8BEAUAAQMB/wQAAR4BoAEfAfEDAAEMAfwB/wHYARADAAFfAbAJAAE/AdAD"
        "AAEPAfICAAHvATACAAGfAZACAAG/AZAEAAHPAfAGAAHPAfAHAAEXAd8B9AIABf8B9AIAAf8B6QEgCAABPgH1AwABjwGgAgABbwGw"
        "BAABCwH2BwABBwH7BQABAQFNAfkEAAGuARABHwHxAwABDAP/AdEDAAF/AYIBrgH8AWAGAAGvAXADAAEHAfwBMAEpAfsDAAF/AcAB"
        "AAEBAe8BoAQAAc8B8AYAAc8B8AYAAToB/wH7AUACAAX/AfQCAAE5Af8B/AFQBgABBAH/AVADAAGPAaABjwGwAW8BwAQAAQsB9gcA"
        "AS8B8gQAAQwB/wH+AXADAAEEAfYBAAEfAfEDAAEKAWIBAgF/AfsDAAGPAY4C/wH6BgAB/wEQBAABXQH/Af4BgAMAAS8B+QEgATwB"
        "/wGwBAABzwHwBgABzwHwBAABAQFtAf8B1wEQDAABBQHPAf4BggUAAS8B9AQAAY8BkAGPAbABbwHABAABCwH2BgABAQHfAUAEAAEM"
        "Af8B/gGQAwABDgHAAQABHwHxBgABBAH/ASACAAGPAf0BQAEXAf8BQAQAAQYB+wQAAQEBnwL/AbIDAAEHA/8BjwGwEgABrwH/AZMP"
        "AAECAY4B/wGyBAABjwGABAABjwGgAgABbwGwBAABCwH2BgABHQH1BgABAQFLAfwDAAGfASABAAEfAfEHAAHfAWACAAGPAfICAAGv"
        "AaAEAAENAfUEAAENAfoBIAEXAf8BIAMAAVwB/wHDAW8BoBIAAf8BsRIAAY8B9AQAAa8BUAQAAW8BwAIAAY8BoAQAAQsB9gUAAQEB"
        "3wFgCAAB3wFQAgAB7wT/AfMGAAG/AXACAAFvAeACAAFvAcAEAAE/AeAEAAFfAdACAAGfAZAGAAGfAYASAAGvAf8BkwUABf8B9AQA"
        "AQIBjgH/AbIEAAG/AVAEAAE/AfACAAHPAXAEAAELAfYFAAEcAfcJAAGfAYACAAHvBP8B8wYAAd8BYAIAAU8B0AIAAW8BwAQAAZ8B"
        "kAQAAY8BoAIAAW8BwAYAAd8BUBIAAQEBfQH/AdcBEAMABf8B9AMAAQUBvwH+AYILAAEOAfYBAAECAf8BIAQAAQsB9gQAAQEBzwFw"
        "CQAB3wGABQABHwHxBgABBAH/ASACAAEPAfICAAGvAaAEAAH/ATAEAAGPAdACAAGfAcAFAAEHAf8VAAFKAf8B+wFQCgABOQH/AfwB"
        "UAwAAQgB/gFAAS0B+wUAAQsB9gQAARwB9wYAAXoBQgEBAUsB/wEwBQABHwHxAwABagFCAQIBbgH7AwABCQH9AUABFwH/AUADAAEG"
        "AfwFAAE/AfoBIAEXAf8BcAIAAQYBcgECAY8B9wUAAc8B8AYAAZ8B8QcAARcB3wH0CgAB/wHpASAHAAHPAWAFAAHPAv8B4gMAAQEE"
        "/wHAAgABXwT/AWACAAGPA/8B9wYAAR8B8QMAAX8D/wHRAwABAQHfAv8B+QQAAQwB9gUAAQkD/wH8AwABBwP/AaAFAAHPAfAGAAGf"
        "AfEIAAEEAaQKAAHGCQABzwFgBQABCAHfAeoBEAMAAQEE/wHAAgABXwT/AWACAAEFAa0B/wHaATAGAAEfAfEDAAEGAb0B/wHHBQAB"
        "CAHfAfwBYAQAAT8B8QYAAVsB7wH8AXAEAAF9Af4BtQYAAc8B8AYAAb8B0B4AAc8BYF4AAf8BUH0AAQQB/H4AAQgB9P8A/wD/AP8A"
        "/wD/ALUAAd8B8QQAAT8C/wHrAVAEAAEBAY0B/gHHAwABjwH/Af0BkwQAAQ4E/wGgAgABCAT/AfADAAEEAa4B/gG1AwABjwGgAgAB"
        "bwHAAgABDQT/ARADAAEPAv8B9AMAAY8BoAIAAS4B+AIAAQsB9wUAAQEB/wHwAgABzwH0AgABjwH3AgABXwHAAwABGQHvAeoBIAQA"
        "AQQBrgH+AaIEAAECAf8B9gQAAT8D/wH6BAABPgP/AYACAAGPA/8BkAMAAQ4E/wGgAgABCAT/AfADAAGPA/8BUAIAAY8BoAIAAW8B"
        "wAIAAQ0E/wEQAwABDwL/AfQDAAGPAaABAAEBAe8BgAIAAQsB9wUAAQEB/wH1AQABAgH/AfQCAAGPAf0CAAFfAcACAAEBAe8C/wH0"
        "BAABrwP/ATADAAEHAfoB+wQAAT8B8AEAARcB/wFAAgABAQH/AcQBAAE4AXACAAGPAaABAwGPAfgDAAEOAfQGAAEIAfsGAAEHAf8B"
        "ggEBAUkBQAIAAY8BoAIAAW8BwAQAAX8BsAcAAQ4B9AMAAY8BoAEAAR0B+QMAAQsB9wUAAQEB/gHbAQABBwH8AfQCAAGPAf8BQAEA"
        "AV8BwAIAAQsB/QEwASsB/gMAAQsB/gFiAQEBjwHQAwABDAHyAe8EAAE/AfACAAG/AZACAAEJAf0GAAGPAaABAAEGAf8BEAIAAQ4B"
        "9AYAAQgB+wYAAR8B9wYAAY8BoAIAAW8BwAQAAX8BsAcAAQ4B9AMAAY8BoAEBAd8BoAMAAQsB9wUAAQEB/gF/ARABDQG7AfQCAAGP"
        "Ab8BoAEAAV8BwAIAAR8B8wIAAe8BUAIAAW8BwQIAAQkB9AMAAR8B4AGvAVADAAE/AfACAAGfAZACAAEPAfUGAAGPAaACAAHvAWAC"
        "AAEOAfQGAAEIAfsGAAFvAeAGAAGPAaACAAFvAcAEAAF/AbAHAAEOAfQDAAGPAaABDAH6BAABCwH3BQABAQH+AS8BYAE/AVsB9AIA"
        "AY8BmwHxAQABXwHAAgABbwHQAgABrwGgAgAB3gEQAgABAgH4AwABbwGQAV8BkAMAAT8B8AIAAb8BcAIAAU8B8AYAAY8BoAIAAZ8B"
        "oAIAAQ4B9AYAAQgB+wYAAa8BkAYAAY8BoAIAAW8BwAQAAX8BsAcAAQ4B9AMAAY8BoAHPAbAEAAELAfcFAAEBAf4BDAHAAY8BCwH0"
        "AgABjwGUAfgBAAFfAcACAAGfAaACAAF/AcABAAEDAfgBAAEIAe8BsgH5AwABvwFQAR8B4AMAAT8B8AEAARgB/wEgAgABbwHQBgAB"
        "jwGgAgABfwHAAgABDgH0BgABCAH7BgAB3wFwBgABjwGgAgABbwHABAABfwGwBwABDgH0AwABjwGrAf4FAAELAfcFAAEBAf4BBgHx"
        "AeoBCwH0AgABjwGQAe4BAAFfAcACAAGvAZACAAFfAeABAAEHAfMBAAG/Af8B/gHqAwAB/wEAAQwB8wMAAT8D/wGzAwABfwHABgAB"
        "jwGgAgABbwHQAgABDgT/AVACAAEIBP8BQAIAAe8BYAEAAY8B/wHQAgABjwT/AcAEAAF/AbAHAAEOAfQDAAGPAv8BYAQAAQsB9wUA"
        "AQEB/gEBAfsB9AELAfQCAAGPAZABfwFQAV8BwAIAAb8BgAIAAU8B8AEAAQkB8AEEAfwBMAEqAfoCAAEEAfwBAAEIAfgDAAE/A/8B"
        "1gMAAX8BwAYAAY8BoAIAAW8B0AIAAQ4E/wFQAgABCAT/AUACAAHvAWABAAGPAf8B0AIAAY8E/wHABAABfwGwBwABDgH0AwABjwH8"
        "AW8B8QQAAQsB9wUAAQEB/gEAAb8B4AELAfQCAAGPAZABHwGwAV8BwAIAAb8BgAIAAU8B8AEAAQoB4AEIAfMCAAH6AgABCQH3AQAB"
        "AwH9AwABPwHwAQABFQHfAXACAAFvAdAGAAGPAaACAAF/AcACAAEOAfQGAAEIAfsGAAHfAXACAAE/AdACAAGPAaACAAFvAcAEAAF/"
        "AbAHAAEOAfQDAAGPAdEBCwH7BAABCwH3BQABAQH+AQABbwGQAQsB9AIAAY8BkAEKAfIBXwHAAgABrwGQAgABXwHgAQABCgHgAQgB"
        "8wIAAfoCAAEOBP8BIAIAAT8B8AIAAT8B8AIAAU8B8AYAAY8BoAIAAZ8BoAIAAQ4B9AYAAQgB+wYAAa8BkAIAAT8B0AIAAY8BoAIA"
        "AW8BwAQAAX8BsAcAAQ4B8wMAAY8BoAEBAf8BYAMAAQsB9wUAAQEB/gMAAQsB9AIAAY8BkAEEAfgBXwHAAgABnwGgAgABfwHAAQAB"
        "CQHwAQQB/AEwASoB+gIAAT8E/wFwAgABPwHwAgABDwHyAgABDwH0BgABjwGgAgAB7wFgAgABDgH0BgABCAH7BgABbwHQAgABPwHQ"
        "AgABjwGgAgABbwHABAABfwGwBwABDwHzAwABjwGgAQABbwHyAwABCwH3BQABAQH+AwABCwH0AgABjwGQAQAB3gFvAcACAAFvAdAC"
        "AAGvAaABAAEGAfMBAAG/Af8B/gHqAgABjwGgAgABbwHAAgABPwHwAgABLwHyAgABCgH8BgABjwGgAQABBgH/ARACAAEOAfQGAAEI"
        "AfsGAAEfAfYCAAE/AdACAAGPAaACAAFvAcAEAAF/AbAEAAGAAgABPwHwAwABjwGgAQABCwH8AwABCwH3BQABAQH+AwABCwH0AgAB"
        "jwGQAQABfwG/AcACAAEvAfMCAAHvAVABAAECAfoBAAEIAe8BwgHqAgAB3wFQAgABLwHxAgABPwHwAQABBAHfAeACAAEBAf8BxAEB"
        "ATgBcAIAAY8BoAEDAY8B+AMAAQ4B9AYAAQgB+wYAAQcB/wFyAQIBnwHQAgABjwGgAgABbwHABAABfwGwBAAB3gFhAQMB3wHAAwAB"
        "jwGgAQABAgH/AXACAAELAfcFAAEBAf4DAAELAfQCAAGPAZABAAEfAf8BwAIAAQsB/QEwASsB/gMAAc8BMAUAAQIB/wEQAgABDQH2"
        "AgABPwT/AUADAAE/A/8BgAIAAY8D/wGQAwABDgT/AdACAAEIAfsHAAGfA/8BcAIAAY8BoAIAAW8BwAIAAQ0E/wEQAgAB3wP/ATAD"
        "AAGPAaACAAF/AfICAAELBP8B8wEAAQEB/gMAAQsB9AIAAY8BkAEAAQkB/wHAAgABAQHvAv8B9AMAAT8B4wUAAQcB/AMAAQgB+wIA"
        "AT8C/wH9AZIEAAEBAY0B/gHHAwABjwH/Af0BkwQAAQ4E/wHQAgABCAH7BwABBAG+Af4BowMAAY8BoAIAAW8BwAIAAQ0E/wEQAgAB"
        "KAHOAf4BowQAAY8BoAIAAQwB/AIAAQsE/wHzAQABAQH+AwABCwH0AgABjwGQAQABAwH/AcADAAEZAe8B6gEgAwABBwH/AZQBEH0A"
        "AW8C/wH+fAABAQF8Ae8B6QEQ/wD/AP8A/wD/AP8A2gAC/wGADAABTwH/AfQUAAEOAv8B/QGBBAABGQHvAeoBIAMAAX8C/wHaATAE"
        "AAEpAd8B7AFyAgABCAX/AfsCAAFvAcACAAGPAaABAAEDAf8DAAELAfcBAAEOAfIEAAH/ASABAAHPAYACAAEOAfYBAAEFAf4DAAEM"
        "AfgCAAEfBP8B9QQAAv8BgAMAAa8BUAcAAU8B/wH0BgABvwHhDAABDgP/Af4BIAIAAQEB7wL/AfQDAAF/A/8B9gMAAQQD/wH+AgAB"
        "CAX/AfsCAAFvAcACAAGPAaACAAHvAUACAAEPAfMBAAEMAfQEAAH/AgABLwHyAgABjwGwAgABvwGAAgABXwHgAgABHwT/AfQEAAH/"
        "BQABPwHQCAABCwH0BQABCAH/AfwMAAEOAfQBAAEWAf8BsAIAAQsB/QEwASsB/gMAAX8BsAEAAUwB/wEQAgABHgH7ATABEwF7BQAB"
        "fwGwBAABbwHAAgABjwGgAgABrwGAAgABTwHgAQABCgH2AwABAgH9AgABCAH7AQABAgH/ASACAAEvAfECAAHfAWAGAAGPAbAEAAH/"
        "BQABCwH1CAABCwH0BQABXwHRAa8BkAsAAQ4B9AIAAW8B8QIAAR8B8wIAAe8BUAIAAX8BsAEAAQEB/wFQAgABXwHQCAABfwGwBAAB"
        "bwHAAgABjwGgAgABXwHAAgABjwGQAQABBwH4AwABBAH7AwAB7wFAAQsB9wMAAQkB+gEAAQYB/AYAAQIB/wEQBAAB/wUAAQQB/AgA"
        "AQsB9AQAAQMB/gEQAQsB9gsAAQ4B9AIAAR8B8wIAAW8B0AIAAa8BoAIAAX8BsAIAAd8BYAIAAX8BkAgAAX8BsAQAAW8BwAIAAY8B"
        "oAIAAR8B8QIAAc8BUAEAAQUB+gEAAZ8B0AEGAfkDAAFPAdABTwHAAwABAQHvATABDgHzBgABDAH2BQAB/wYAAc8BQAcAAQsB9AQA"
        "AR4B4gIAAc8BQAoAAQ4B9AIAAR8B8wIAAZ8BoAIAAX8BwAIAAX8BsAEAAQEB/wFAAgABXwHQCAABfwGwBAABbwHAAgABjwGgAgAB"
        "DAH1AQABAQH/AgABAgH8AQAB3wHxAQgB9gMAAQoB+AHfATAEAAFvAcABjwGgBgABfwGwBQAB/wYAAV8BsAcAAQsB9AQAAc8BMAIA"
        "AR0B4goAAQ4B9AIAAW8B8QIAAa8BkAIAAV8B4AIAAX8BsAEAATsB/QMAAR4B/QFiBwABfwGwBAABbwHAAgABjwGgAgABBwH5AQAB"
        "BQH7AwAB/gEAAf0B9AEKAfQDAAEBAf8B+AUAAQ0B9gH/ARAFAAECAf4BEAUAAf8GAAENAfMHAAELAfQUAAEOAfQBAAEWAf8BsAIA"
        "Ab8BgAIAAU8B8AIAAX8D/wGhAwABBAHvAf8B6gFABQABfwGwBAABbwHAAgABjwGgAgABAwH9AQABCQH2AwAB7wEDAfYB9wEMAfEE"
        "AAGfAfEFAAEEAf8B9wYAAQwB9QYAAf8GAAEGAfoHAAELAfQUAAEOA/8B/gEgAgABvwGAAgABTwHwAgABfwL/AfwBIAQAAQYBvwH/"
        "AfkFAAF/AbAEAAFvAcACAAGPAaADAAHvARABDQHyAwABvwEnAfEB2gEOAfADAAEBAf8B9wYAAa8B0AYAAX8BoAYAAf8HAAHvASAG"
        "AAELAfQUAAEOAv8B/QGBAwABrwGQAgABXwHgAgABfwGwAQEBnwHhBgABOAH/AVAEAAF/AbAEAAFvAcACAAGPAaADAAGfAWABLwHQ"
        "AwABnwE6AeABrgEPAdADAAELAfkB7wEgBQABfwGwBQABAgH+ARAGAAH/BwABfwGQBgABCwH0FAABDgH0BgABnwGgAgABfwHQAgAB"
        "fwGwAQABCwH5BwABjwGgBAABfwGwBAABbwHAAgABjwGgAwABTwGgAW8BgAMAAW8BXQGgAW8BPwGgAwABXwHgAW8BsAUAAX8BsAUA"
        "AQwB9AcAAf8HAAEOAfEGAAELAfQUAAEOAfQGAAFvAdACAAGvAaACAAF/AbABAAECAf8BEAYAAV8BwAQAAX8BsAQAAV8BwAIAAY8B"
        "kAMAAQ8B4AGvAUADAAFPAY8BcAE/AY8BgAMAAe8BQAENAfQFAAF/AbAFAAFvAaAHAAH/BwABCAH4BgABCwH0FAABDgH0BgABLwHz"
        "AgAB7wFQAgABfwGwAgABrwGABgABjwGwBAABfwGwBAABPwHwAgABvwFwAwABCwHzAe8EAAEvAd8BMAEPAd8BUAIAAQkB+wEAAQQB"
        "/gUAAX8BsAQAAQIB/gEQBwAB/wcAAQEB/wEQBQABCwH0FAABDgH0BgABCwH9ATABKwH+AwABfwGwAgABPwHxAgABSwFiARABKAH/"
        "AWAEAAF/AbAEAAEOAfsBIAEYAf8BIAMAAQYC+gQAAQ8B/wEAAQwB/wEwAgABPwHxAgABvwGABAABfwGwBAABCwH0CAAB/wgAAZ8B"
        "cAUAAQsB9BQAAQ4B9AYAAQEB7wL/AfMDAAF/AbACAAEMAfgCAAFPA/8B+wUAAX8BsAQAAQQD/wH3BAABAgH/AfYEAAENAfwBAAEI"
        "Af8BEAIAAd8BcAIAAS8B8gQAAX8BsAQAAU8E/wH5BAAB/wgAAR8B4AUAAQsB9BQAAQ4B9AcAARkB7wH/AVADAAF/AbACAAEEAf8B"
        "EAEAAQQBnAHvAesBUAUAAX8BsAUAASoB7wHrAUAFAAHfAfEEAAEKAfkBAAEFAf4CAAEHAf0DAAEJAfsEAAF/AbAEAAFfBP8B+QQA"
        "Af8IAAEKAfYFAAELAfQfAAGPAeJNAAH/CAABAgH9BQABCwH0HwABCwH9TQAC/wGABwABvwFQAwABTwH/AfQgAAG0TQAC/wGADAAB"
        "TwH/AfSLAAEPBv8BQHgAAQ8G/wFA/wD/AP8A/wCGAAGfAXB+AAEKAfQNAAEOAfASAAHPATAMAAEDAc8B/wFgCgABDgHxCAABLwHQ"
        "BgABCAH2BAABBwH5BgABTwH/Af0fAAHOARAMAAEOAfASAAHPATAMAAEvAv8BYAoAAQ4B8QgAAS8B0AYAAQgB9gQAAQcB+QYAAU8B"
        "/wH9HwABHQGwDAABDgHwEgABzwEwDAABfwGxDAABDgHxCAABLwHQBgABCAH2BAABBwH5BwABAQH9LQABDgHwEgABzwEwDAABrwFQ"
        "DAABDgHxFgABBwH5BwABAQH9LQABDgHwEgABzwEwDAABrwFADAABDgHxFgABBwH5BwABAQH9JQABAQFrAe8B6wFAAwABDgHwAX4B"
        "/QFgBAABAQGNAf4BxwQAATsB/gGhAc8BMAMAAQcBzwH8AVADAAEOBP8BYAMAATsB/gGhAc8BMAIAAQ4B8QFcAf4BgAMAAQQC/wHQ"
        "BQAC/wH2BAABBwH5AgABvwGgAwABAQH9BQAB3wFOAeYBCwH8ASACAAEOAfEBXAH+AYAEAAEpAe8B6wEwCwABCwP/AfcDAAEOAfkC"
        "/wH5BAABTgP/AWACAAEFAv8B/AHPATACAAEBAd8C/wH4AwABDgT/AWACAAEEAv8B/AHPATACAAEOAfcC/wH4AwABBAL/AdAFAAL/"
        "AfYEAAEHAfkBAAELAfkEAAEBAf0FAAHfAe8B/wG/Af8BsAIAAQ4B9wL/AfgDAAEDAe8C/wH1CwABCQGTARABFgH/ARACAAEOAf8B"
        "YAEXAf8BMAIAAQEB7wHEAQEBOAFQAgABDgH6ARABTgH/ATACAAEMAf0BQQEWAf8BMAQAAb8BQAQAAQ4B+wEgAT4B/wEwAgABDgH+"
        "AWEBGQH/BQABLwHQBgABCAH2BAABBwH5AQABzwGABAABAQH9BQAB3wFwAa8B4gEuAfACAAEOAf4BYQEZAf8DAAEMAfwBMAEqAf8B"
        "EA4AAb8BQAIAAQ4B+QIAAa8BoAIAAQcB/QYAAV8B4AEAAQUB/wEwAgABPwHhAgABbwGgBAABvwFABAABXwHgAQABBAH/ATACAAEO"
        "AfgCAAHvASAEAAEvAdAGAAEIAfYEAAEHAfkBHAH4BQABAQH9BQAB3wEQAV8BoAELAfECAAEOAfgCAAHvASACAAE/AfECAAHfAXAL"
        "AAFbAe8C/wFQAgABDgHzAgABTwHQAgABDAH2BgABjwGQAgAB/wEwAgABjwGQAgABHwHQBAABvwFABAABjwGQAgAB/wEwAgABDgHz"
        "AgABzwFABAABLwHQBgABCAH2BAABBwH6Ad8BoAUAAQEB/QUAAd8BAAFPAZABCgHyAgABDgHzAgABzwFAAgABbwGwAgABjwGgCgAB"
        "CgT/AWACAAEOAfECAAE/AeACAAENAfMGAAGvAXACAAHfATACAAGvBP8B4AQAAb8BQAQAAa8BcAIAAd8BMAIAAQ4B8QIAAb8BQAQA"
        "AS8B0AYAAQgB9gQAAQcC/wHyBQABAQH9BQAB3wEAAT8BkAEJAfICAAEOAfECAAG/AUACAAGPAZACAAFvAbAKAAFPAfcBIAEAAa8B"
        "YAIAAQ4B8QIAAT8B4AIAAQ0B8wYAAa8BcAIAAd8BMAIAAa8E/wHwBAABvwFABAABrwFwAgAB3wEwAgABDgHxAgABvwFABAABLwHQ"
        "BgABCAH2BAABBwH/AVcB/QUAAQEB/QUAAd8BAAE/AZABCQHzAgABDgHxAgABvwFAAgABjwGQAgABbwGwCgABjwGAAgABzwFgAgAB"
        "DgHzAgABTwHQAgABDAH2BgABjwGQAgAB/wEwAgABjwFwCAABvwFABAABjwGQAgAB/wEwAgABDgHxAgABvwFABAABLwHQBgABCAH2"
        "BAABBwH5AQABvwGQBAABAQH+BQAB3wEAAT8BkAEJAfMCAAEOAfECAAG/AUACAAFvAbACAAGPAaAKAAGPAXABAAEDAf8BYAIAAQ4B"
        "+QIAAa8BkAIAAQcB/QYAAV8B4AEAAQUB/wEwAgABTwHACAABvwFABAABXwHgAQABBAH/ATACAAEOAfECAAG/AUAEAAEvAdAGAAEI"
        "AfYEAAEHAfkBAAEeAfUFAAH/BQAB3wEAAT8BkAEJAfMCAAEOAfECAAG/AUACAAE/AfECAAHfAXAKAAFfAeQBAQFeAf8BYAIAAQ4B"
        "/wFgARcB/wEwAgABAQHvAcMBAAE3AVACAAEOAfsBIAFOAf8BMAIAAQwB+wFBAQIBWgFwBAABvwFABAABDgH7ASABPgH/ATACAAEO"
        "AfECAAG/AUAEAAEvAdAGAAEIAfYEAAEHAfkBAAEEAf8BIAQAAc8BkAQAAd8BAAE/AZABCQHzAgABDgHxAgABvwFAAgABDQH8ATAB"
        "KgH/ARAKAAENAv8B/AGfAWACAAEOAfkC/wH5BAABTwP/AWACAAEEAv8B/AHPATACAAEBAd8D/wFwBAABvwFABAABBAL/AfwBzwEg"
        "AgABDgHxAgABvwFAAgABHwT/AbAEAAEIAfYEAAEHAfkCAAGfAcAEAAFPAv8BEAIAAd8BAAE/AZABCQHzAgABDgHxAgABvwFAAgAB"
        "AwP/AfYLAAEBAZ4B/QGAAZ8BYAIAAQ4B8AF+Af0BYAQAAQEBjQH+AcYEAAE7Af4BoQHPATADAAEHAc8B/QGlBQABvwFABQABOwH+"
        "AaEBzwEgAgABDgHxAgABvwFAAgABHwT/AbAEAAEIAfYEAAEHAfkCAAENAfgEAAEFAd8B/wEQAgAB3wEAAT8BkAEJAfMCAAEOAfEC"
        "AAG/AUADAAEpAe8B6wFAPwAB7wEQFAABCQH2ZwABAgH9FQABCwH1ZAABBAGkARABTQH3FQABTwHxZAABBQP/AcATAAEPAv8BoGUA"
        "AVsB7wHYFAABDwH/Aen/AP8AJgAC/wHwfQAC/wHwfQAC/wHwfQAC/wHwfQAC/wHw/wBhAAECAa4B/QUAAV8BgAQAAQoB/gGzbwAB"
        "DQH/Af4FAAFfAYAEAAEKAv8BEDUAAQYB+TcAAS8B9AYAAV8BgAUAAQIB3wFQNQABBgH5NwABTwHABgABXwGABgABjwFwNQABBgH5"
        "NwABTwGwBgABXwGABgABfwGAFAABDwHwAX4B/QFgBAABKwHvAbEBrwFQAwABHwHgAUwB/QGQAwABGQHfAewBYAMAAZ8E/wEQAgAB"
        "DgHxAgABvwFAAgABvwFAAgABHwHwAQABDgHxBAAB3wEgAQABbwHAAgABnwGgAgABrwFgAgABDgHzAgABCQT/ASAEAAFfAbAGAAFf"
        "AYAGAAF/AYAUAAEPAfkC/wH4AwABAwL/Af4BvwFQAwABHwHlAv8B9gIAAQIB7wL/AfcDAAGfBP8BEAIAAQ4B8QIAAb8BQAIAAW8B"
        "oAIAAW8BoAEAAQoB9AQAAf4CAAEKAfgBAAEEAf0DAAFPAcACAAFPAcACAAEJBP8BIAQAAV8BsAYAAV8BgAYAAX8BgBQAAQ8B/wFg"
        "ARcB/wEgAgABDAH8ASABPQH/AVADAAEfAe4BkgECAXUCAAEIAfwBMAETAZYEAAEGAfkFAAEOAfECAAG/AUACAAEfAfACAAG/AUAB"
        "AAEGAfcDAAEDAfoDAAHfAUABHgHyAwABDgHyAgABrwFgBQABBQH4BQABfwGQBgABXwGABgABbwGgFAABDwH4AgABvwGQAgABPwHx"
        "AQABAgH/AVADAAEfAfkFAAEKAfYHAAEGAfkFAAEOAfECAAG/AUACAAEKAfUBAAEBAf4CAAECAfsDAAEHAfYDAAEvAeEBvwFgAwAB"
        "CAH4AgAB/wEQBQABPwGwBAABBAHvAWAGAAFfAYAGAAEvAfUBEAMAAVsB7wHZAVEBAwGUCgABDwHzAgABXwHAAgABbwGwAgAB3wFQ"
        "AwABHwHyBQABBwH7ARAGAAEGAfkFAAEOAfECAAG/AUACAAEFAfoBAAEHAfkDAAH+AQABbwGQAQoB8wMAAQYB/gH6BAABAgH+AQAB"
        "BgH6BQABAQHtBAABCgH/AfkHAAFfAYAGAAEGAe8B/gMABf8B9AoAAQ8B8QIAAT8B0AIAAY8BkAIAAb8BUAMAAR8B4AYAAb8B/QGn"
        "ARAEAAEGAfkFAAEOAfECAAG/AUADAAH/AQABDAHzAwABvwEQAa8B4AEOAfAEAAG/AeAFAAG/AUABDAH0BQABDAHhBAABCgH/AfkH"
        "AAFfAYAGAAEGAe8B/gMAAbQBEAEnAb8B/AFgCgABDwHxAgABPwHgAgABjwGQAgABvwFQAwABHwHgBgABAwF7Ae8B9AQAAQYB+QUA"
        "AQ4B8QIAAb8BQAMAAZ8BYAEvAdADAAF/AVAB+QHzAR8BsAMAAQEB7wH0BQABXwGgAS8B0AUAAa8BMAUAAQQB7wFgBgABXwGABgAB"
        "LwH2ARATAAEPAfMCAAFfAcACAAFvAbACAAHfAVADAAEfAeAIAAEGAf0EAAEFAfkFAAEOAfICAAHfAUADAAFPAbABfwFwAwABPwGE"
        "AfEB2AFPAXADAAEMAfgB/gEQBAABDgHxAY8BcAQAAQgB9QcAAX8BkAYAAV8BgAYAAV8BsBQAAQ8B+AIAAb8BkAIAAT8B8QEAAQIB"
        "/wFQAwABHwHgCQAB/wQAAQUB+gUAAQwB9AEAAQIB/wFAAwABDgHxAd8BIAMAAQ8ByQHAAYwBjwFAAwABjwGgAW8BwAQAAQgB9wHv"
        "ARAEAAFfAYAHAAFfAbAGAAFfAYAGAAF/AYAUAAEPAf8BYAEYAf8BMAIAAQ0B/AEwAT0B/wFQAwABHwHgBQABCgGUARABKgH+BAAB"
        "AwH/AUAEAAEJAf0BMAE9Af8BQAMAAQgB+QH8BAABDAH9AXABPwHfAwABBAH9AQABCgH4BAABAgH/AfsEAAEDAfoIAAFfAbAGAAFf"
        "AYAGAAF/AYAUAAEPAfkC/wH4AwABAwL/Af4BvwFQAwABHwHgBQABCwP/AfUFAAHfAv8BEAIAAQIC/wH7Ab8BQAMAAQMB/wH2BAAB"
        "CAH/ASABDgH8AwABHgHzAQABAQHvAUAEAAHPAfUEAAEMBP8BIAQAAU8BsAYAAV8BgAYAAX8BgBQAAQ8B8AGOAf0BYAQAASsB/wGy"
        "Aa8BUAMAAR8B4AUAAQEBawHvAdoBMAUAARoB7wH/ARADAAFMAf4BkAG/AUAEAAHfAfEEAAEEAf0BAAEJAfgDAAHPAXACAAE/AeEE"
        "AAFvAfAEAAENBP8BIAQAAU8BwAYAAV8BgAYAAY8BcBQAAQ8B8AoAAa8BUDwAAX8BoA4AAS8B9AYAAV8BgAUAAQIB3wFQFAABDwHw"
        "CgABrwFQPAAB7wFADgABDQH/Af4FAAFfAYAEAAEKAv8BEBQAAQ8B8AoAAa8BUDsAAQkB/Q8AAQIBrgH9BQABXwGABAABCgH+AbMV"
        "AAEPAfAKAAGvAVA6AAEPAf8B9RcAAV8BgBwAAQ8B8AoAAa8BUDoAAQ8B/QFQFwABXwGA/wCcAA==";
        int b64Val(char c) {
            if (c >= 'A' && c <= 'Z') return c - 'A';
            if (c >= 'a' && c <= 'z') return c - 'a' + 26;
            if (c >= '0' && c <= '9') return c - '0' + 52;
            if (c == '+') return 62;
            if (c == '/') return 63;
            return -1;
        }
        std::vector<uint8_t> decodeAtlasRGBA() {
            std::vector<uint8_t> rle;
            rle.reserve(13000);
            int val = 0, bits = -8;
            for (const char* p = kAtlasB64; *p; ++p) {
                int d = b64Val(*p);
                if (d < 0) continue;
                val = (val << 6) | d;
                bits += 6;
                if (bits >= 0) {
                    rle.push_back(uint8_t((val >> bits) & 0xFF));
                    bits -= 8;
                }
            }
            std::vector<uint8_t> rgba(size_t(kAtlasW * kAtlasH * 4), 255);
            size_t out = 0;
            const size_t totalPixels = size_t(kAtlasW * kAtlasH);
            for (size_t i = 0; i + 1 < rle.size() && out < totalPixels; i += 2) {
                uint8_t count = rle.at(i);
                uint8_t packed = rle.at(i + 1);
                uint8_t a0 = uint8_t((packed >> 4) * 17);
                uint8_t a1 = uint8_t((packed & 0x0F) * 17);
                for (uint8_t c = 0; c < count && out + 1 < totalPixels; ++c) {
                    rgba.at(out * 4 + 3) = a0;
                    rgba.at((out + 1) * 4 + 3) = a1;
                    out += 2;
                }
            }
            return rgba;
        }
        using Color4 = std::array<float, 4>;
        struct Builder {
            int width = 1, height = 1;
            std::vector<float> vertices;
            void emitQuad(float x0, float y0, float x1, float y1,
                          float u0, float v0, float u1, float v1, const Color4& color) {
                auto px = [&](float x) { return x / float(width) * 2.0f - 1.0f; };
                auto py = [&](float y) { return 1.0f - y / float(height) * 2.0f; };
                float ax = px(x0), bx = px(x1), ay = py(y0), by = py(y1);
                const std::array<float, 4> vx = {ax, bx, bx, ax};
                const std::array<float, 4> vy = {ay, ay, by, by};
                const std::array<float, 4> vu = {u0, u1, u1, u0};
                const std::array<float, 4> vv = {v0, v0, v1, v1};
                const std::array<int, 6> order = {0, 1, 2, 0, 2, 3};
                for (int k : order) {
                    vertices.insert(vertices.end(), {
                        vx.at(k), vy.at(k), vu.at(k), vv.at(k),
                                    color.at(0), color.at(1), color.at(2), color.at(3)
                    });
                }
                          }
                          void quad(float x0, float y0, float x1, float y1, const Color4& color) {
                              const float u = 242.0f / float(kAtlasW);
                              const float v = 162.0f / float(kAtlasH);
                              emitQuad(x0, y0, x1, y1, u, v, u, v, color);
                          }
                          float textWidth(const std::string& text, float scale) {
                              return text.empty() ? 0.0f : float(text.size()) * kGlyphAdvance * scale;
                          }
                          void text(const std::string& text, float centerX, float topY, float scale, const Color4& color) {
                              float x = centerX - textWidth(text, scale) * 0.5f;
                              const float gw = kCellW * scale;
                              const float gh = kCellH * scale;
                              for (char ch : text) {
                                  int idx = int(uint8_t(ch)) - 32;
                                  if (idx > 0 && idx < 95) {
                                      int col = idx % 16;
                                      int row = idx / 16;
                                      float u0 = (col * kCellW) / float(kAtlasW);
                                      float v0 = (row * kCellH) / float(kAtlasH);
                                      float u1 = ((col + 1) * kCellW) / float(kAtlasW);
                                      float v1 = ((row + 1) * kCellH) / float(kAtlasH);
                                      emitQuad(x, topY, x + gw, topY + gh, u0, v0, u1, v1, color);
                                  }
                                  x += kGlyphAdvance * scale;
                              }
                          }
        };
    }  // namespace
    LoadingScreen::LoadingScreen() = default;
    LoadingScreen::~LoadingScreen() { shutdown(); }
    bool LoadingScreen::init() {
        if (ready_) return true;
        if (!program_.build(shaders::overlayVertex(), shaders::overlayFragment(), "sushi-loading")) return false;
        if (!gl::pfnGenBuffers) return false;
        std::vector<uint8_t> rgba = decodeAtlasRGBA();
        glGenTextures(1, &atlasTexture_);
        glBindTexture(GL_TEXTURE_2D, atlasTexture_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kAtlasW, kAtlasH, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        ready_ = true;
        return true;
    }
    void LoadingScreen::shutdown() {
        program_ = gl::Program();
        if (atlasTexture_) { glDeleteTextures(1, &atlasTexture_); atlasTexture_ = 0; }
        ready_ = false;
    }
    void LoadingScreen::draw(const std::string& status, float progress, const std::string& title, int width, int height) {
        if (!ready_ && !init()) return;
        width = std::max(1, width);
        height = std::max(1, height);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        Builder b;
        b.width = width;
        b.height = height;
        const Color4 white   = {0.82f, 0.82f, 0.82f, 1.0f};
        const Color4 dim     = {0.58f, 0.58f, 0.58f, 1.0f};
        const Color4 red     = {0.72f, 0.03f, 0.03f, 1.0f};
        const Color4 barBack = {0.04f, 0.04f, 0.04f, 1.0f};
        const Color4 barEdge = {0.42f, 0.04f, 0.04f, 1.0f};
        float w = float(width), h = float(height);
        float titleScale = std::max(0.75f, h / 580.0f);
        float midScale   = std::max(0.60f, h / 740.0f);
        float smallScale = std::max(0.50f, h / 920.0f);
        b.text("SUSHI-CPP", w * 0.5f, h * 0.16f, midScale, white);
        b.text("ATI Sushi Engine", w * 0.5f, h * 0.21f, titleScale, white);
        b.text(title, w * 0.5f, h * 0.27f, titleScale, white);
        b.text(status, w * 0.5f, h * 0.44f, midScale, red);
        float barX0 = w * 0.30f, barX1 = w * 0.70f, barY = h * 0.50f, barH = std::max(12.0f, h * 0.028f);
        b.quad(barX0 - 1.5f, barY - 1.5f, barX1 + 1.5f, barY + barH + 1.5f, barEdge);
        b.quad(barX0, barY, barX1, barY + barH, barBack);
        float fill = std::clamp(progress, 0.0f, 1.0f);
        if (fill > 0.0f) b.quad(barX0, barY, barX0 + (barX1 - barX0) * fill, barY + barH, red);
        std::string percent = std::to_string(int(fill * 100.0f + 0.5f)) + "%";
        b.text(percent, w * 0.5f, barY + barH + 10.0f, smallScale, dim);
        b.text("This is a community project", w * 0.5f, h * 0.90f, smallScale, dim);
        b.text("Not affiliated with ATI Research, Inc.", w * 0.5f, h * 0.935f, smallScale, dim);
        GLuint vbo = 0;
        gl::pfnGenBuffers(1, &vbo);
        gl::pfnBindBuffer(GL_ARRAY_BUFFER, vbo);
        gl::pfnBufferData(GL_ARRAY_BUFFER, GLsizeiptr(b.vertices.size() * sizeof(float)), b.vertices.data(), GL_STREAM_DRAW);
        program_.use();
        if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atlasTexture_);
        program_.set1i("u_image", 0);
        gl::pfnVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(0));
        gl::pfnEnableVertexAttribArray(0);
        gl::pfnVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(8));
        gl::pfnEnableVertexAttribArray(1);
        gl::pfnVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(16));
        gl::pfnEnableVertexAttribArray(2);
        for (int i = 3; i < 8; ++i) gl::pfnDisableVertexAttribArray(i);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES, 0, GLsizei(b.vertices.size() / 8));
        glDisable(GL_BLEND);
        for (int i = 0; i < 3; ++i) gl::pfnDisableVertexAttribArray(i);
        gl::pfnBindBuffer(GL_ARRAY_BUFFER, 0);
        if (gl::pfnDeleteBuffers) gl::pfnDeleteBuffers(1, &vbo);
    }
}  // namespace sushi
