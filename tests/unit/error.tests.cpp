#include <catch2/catch_test_macros.hpp>
#include <influxdb-lite/error.hpp>
#include <influxdb-lite/expected.hpp>

using namespace influxdb::lite;

TEST_CASE("ErrorCode 枚举", "[error]") {
    GIVEN("ErrorCode 枚举值") {
        THEN("Ok 为 0") {
            REQUIRE(static_cast<uint32_t>(ErrorCode::Ok) == 0);
        }

        AND_THEN("InvalidArgument 为 1") {
            REQUIRE(static_cast<uint32_t>(ErrorCode::InvalidArgument) == 1);
        }
    }
}

TEST_CASE("Error 创建", "[error]") {
    GIVEN("一个默认错误") {
        Error err;

        THEN("code 为 Ok") {
            REQUIRE(err.code() == ErrorCode::Ok);
        }

        AND_THEN("message 为 ok") {
            REQUIRE(err.message() == "ok");
        }

        AND_THEN("is_ok 返回 true") {
            REQUIRE(err.is_ok());
        }

        AND_THEN("operator bool 返回 false") {
            REQUIRE(!err);
        }
    }

    GIVEN("一个带消息的错误") {
        Error err(ErrorCode::IoError, "disk full");

        THEN("code 正确") {
            REQUIRE(err.code() == ErrorCode::IoError);
        }

        AND_THEN("message 正确") {
            REQUIRE(err.message() == "disk full");
        }

        AND_THEN("is_ok 返回 false") {
            REQUIRE(!err.is_ok());
        }

        AND_THEN("operator bool 返回 true") {
            REQUIRE(static_cast<bool>(err));
        }
    }
}

TEST_CASE("Error 工厂方法", "[error]") {
    THEN("invalid_argument 工厂方法") {
        auto err = Error::invalid_argument("null pointer");
        REQUIRE(err.code() == ErrorCode::InvalidArgument);
        REQUIRE(err.message() == "null pointer");
    }

    AND_THEN("database_closed 工厂方法") {
        auto err = Error::database_closed();
        REQUIRE(err.code() == ErrorCode::DatabaseClosed);
        REQUIRE(err.message() == "database is closed");
    }

    AND_THEN("database_not_found 工厂方法") {
        auto err = Error::database_not_found("/path/to/db");
        REQUIRE(err.code() == ErrorCode::DatabaseNotFound);
        REQUIRE(err.message().find("/path/to/db") != std::string_view::npos);
    }

    AND_THEN("database_already_exists 工厂方法") {
        auto err = Error::database_already_exists("/path/to/db");
        REQUIRE(err.code() == ErrorCode::DatabaseAlreadyExists);
        REQUIRE(err.message().find("/path/to/db") != std::string_view::npos);
    }

    AND_THEN("io_error 工厂方法") {
        auto err = Error::io_error("read failed");
        REQUIRE(err.code() == ErrorCode::IoError);
    }

    AND_THEN("resource_exhausted 工厂方法") {
        auto err = Error::resource_exhausted("memory limit");
        REQUIRE(err.code() == ErrorCode::ResourceExhausted);
    }

    AND_THEN("concurrent_modification 工厂方法") {
        auto err = Error::concurrent_modification("conflict");
        REQUIRE(err.code() == ErrorCode::ConcurrentModification);
    }

    AND_THEN("timeout 工厂方法") {
        auto err = Error::timeout("operation timed out");
        REQUIRE(err.code() == ErrorCode::Timeout);
    }

    AND_THEN("cancelled 工厂方法") {
        auto err = Error::cancelled("operation cancelled");
        REQUIRE(err.code() == ErrorCode::Cancelled);
    }

    AND_THEN("serialization_error 工厂方法") {
        auto err = Error::serialization_error("json error");
        REQUIRE(err.code() == ErrorCode::SerializationError);
    }

    AND_THEN("deserialization_error 工厂方法") {
        auto err = Error::deserialization_error("parse error");
        REQUIRE(err.code() == ErrorCode::DeserializationError);
    }
}

TEST_CASE("Error 状态查询", "[error]") {
    GIVEN("一个错误") {
        Error err(ErrorCode::CorruptedData, "bad data");

        THEN("is_ok 返回 false") {
            REQUIRE(!err.is_ok());
        }

        AND_THEN("operator bool 返回 true") {
            REQUIRE(err);
        }
    }
}

TEST_CASE("Error 转换", "[error]") {
    GIVEN("一个错误") {
        Error err(ErrorCode::Timeout, "operation timed out");

        THEN("to_string 返回消息") {
            REQUIRE(err.to_string() == "operation timed out");
        }
    }
}

TEST_CASE("Result 别名", "[error]") {
    GIVEN("Result<bool, Error> 类型") {
        Result<bool> success = make_expected<bool, Error>(true);
        Result<bool> failure = make_unexpected<bool, Error>(Error::invalid_argument("bad"));

        THEN("成功值可用") {
            REQUIRE(success.has_value());
            REQUIRE(*success == true);
        }

        AND_THEN("错误值可用") {
            REQUIRE(!failure);
            REQUIRE(failure.error().code() == ErrorCode::InvalidArgument);
        }
    }
}
