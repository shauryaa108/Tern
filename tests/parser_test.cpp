#include <string>

#include "http/parser.hpp"
#include "test_util.hpp"

using namespace tern;

static ParseStatus parse(Parser& p, const std::string& s) { return p.feed(s); }

void valid_get() {
    Parser p;
    CHECK(parse(p, "GET /hello HTTP/1.1\r\nHost: x\r\n\r\n") == ParseStatus::Complete);
    CHECK(p.request().method == "GET");
    CHECK(p.request().target == "/hello");
    CHECK(p.request().path == "/hello");
    CHECK(p.request().version == "HTTP/1.1");
}

void headers_are_case_insensitive_and_trimmed() {
    Parser p;
    CHECK(parse(p, "GET / HTTP/1.1\r\nHOST:   example.com  \r\nUser-Agent: curl/8\r\n\r\n") == ParseStatus::Complete);
    CHECK(p.request().header("host") == "example.com");
    CHECK(p.request().header("user-agent") == "curl/8");
}

void query_is_split_from_path() {
    Parser p;
    CHECK(parse(p, "GET /a/b?x=1&y=2 HTTP/1.1\r\nHost: x\r\n\r\n") == ParseStatus::Complete);
    CHECK(p.request().path == "/a/b");
    CHECK(p.request().query == "x=1&y=2");
}

void path_is_percent_decoded() {
    Parser p;
    CHECK(parse(p, "GET /a%20b%2Fc HTTP/1.1\r\nHost: x\r\n\r\n") == ParseStatus::Complete);
    CHECK(p.request().path == "/a b/c");
}

void invalid_percent_encoding() {
    for (const char* t : {"/%zz", "/%4", "/%", "/%00"}) {
        Parser p;
        CHECK(parse(p, std::string("GET ") + t + " HTTP/1.1\r\nHost: x\r\n\r\n") == ParseStatus::Error);
        CHECK(p.error_status() == 400);
    }
}

void post_with_body() {
    Parser p;
    CHECK(parse(p, "POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: 5\r\n\r\nhello") == ParseStatus::Complete);
    CHECK(p.request().body == "hello");
}

void body_arrives_in_pieces() {
    Parser p;
    CHECK(parse(p, "POST /e HTTP/1.1\r\nHost: x\r\nContent-Length: 6\r\n\r\nabc") == ParseStatus::Incomplete);
    CHECK(p.headers_complete());
    CHECK(parse(p, "def") == ParseStatus::Complete);
    CHECK(p.request().body == "abcdef");
}

void request_delivered_one_byte_at_a_time() {
    const std::string raw = "POST /e HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\n\r\nxyz";
    Parser p;
    ParseStatus s = ParseStatus::Incomplete;
    for (size_t i = 0; i < raw.size(); ++i) {
        s = p.feed(std::string_view(&raw[i], 1));
        if (i + 1 < raw.size()) CHECK(s == ParseStatus::Incomplete);
    }
    CHECK(s == ParseStatus::Complete);
    CHECK(p.request().body == "xyz");
}

void partial_header_is_incomplete() {
    Parser p;
    CHECK(parse(p, "GET /hello HTTP/1.1\r\nHos") == ParseStatus::Incomplete);
    CHECK(parse(p, "t: x\r\n\r\n") == ParseStatus::Complete);
}

void pipelined_requests() {
    Parser p;
    CHECK(parse(p, "GET /one HTTP/1.1\r\nHost: x\r\n\r\nGET /two HTTP/1.1\r\nHost: x\r\n\r\n") == ParseStatus::Complete);
    Request first = p.take();
    CHECK(first.path == "/one");
    CHECK(p.feed({}) == ParseStatus::Complete);
    CHECK(p.take().path == "/two");
    CHECK(p.feed({}) == ParseStatus::Incomplete);
    CHECK(!p.has_buffered());
}

void leading_blank_lines_are_ignored() {
    Parser p;
    CHECK(parse(p, "\r\n\r\nGET / HTTP/1.1\r\nHost: x\r\n\r\n") == ParseStatus::Complete);
}

void missing_host_http11() {
    Parser p;
    CHECK(parse(p, "GET / HTTP/1.1\r\n\r\n") == ParseStatus::Error);
    CHECK(p.error_status() == 400);
}

void http10_needs_no_host() {
    Parser p;
    CHECK(parse(p, "GET / HTTP/1.0\r\n\r\n") == ParseStatus::Complete);
    CHECK(!p.request().keep_alive());
}

void unsupported_version() {
    Parser p;
    CHECK(parse(p, "GET / HTTP/2.0\r\nHost: x\r\n\r\n") == ParseStatus::Error);
    CHECK(p.error_status() == 505);
}

void garbage_request_line() {
    for (const char* line : {"GARBAGE\r\n\r\n", "GET\r\n\r\n", "GET /\r\n\r\n", "get / HTTP/1.1\r\n\r\n",
                             "GET  / HTTP/1.1\r\n\r\n", "GET noslash HTTP/1.1\r\n\r\n"}) {
        Parser p;
        CHECK(parse(p, line) == ParseStatus::Error);
        CHECK(p.error_status() == 400);
    }
}

void header_without_colon() {
    Parser p;
    CHECK(parse(p, "GET / HTTP/1.1\r\nHost: x\r\nBadHeader\r\n\r\n") == ParseStatus::Error);
    CHECK(p.error_status() == 400);
}

void header_with_space_in_name() {
    Parser p;
    CHECK(parse(p, "GET / HTTP/1.1\r\nHost: x\r\nBad Name: v\r\n\r\n") == ParseStatus::Error);
}

void obs_fold_rejected() {
    Parser p;
    CHECK(parse(p, "GET / HTTP/1.1\r\nHost: x\r\n folded: v\r\n\r\n") == ParseStatus::Error);
}

void nul_byte_in_header() {
    Parser p;
    std::string raw = "GET / HTTP/1.1\r\nHost: x\r\nX: a";
    raw.push_back('\0');
    raw += "b\r\n\r\n";
    CHECK(parse(p, raw) == ParseStatus::Error);
}

void oversized_header_block() {
    ParserLimits lim;
    lim.max_header_bytes = 256;
    Parser p(lim);
    std::string raw = "GET / HTTP/1.1\r\nHost: x\r\nX: " + std::string(1000, 'a') + "\r\n\r\n";
    CHECK(parse(p, raw) == ParseStatus::Error);
    CHECK(p.error_status() == 431);
}

void oversized_header_without_terminator() {
    ParserLimits lim;
    lim.max_header_bytes = 256;
    Parser p(lim);
    CHECK(parse(p, std::string(1000, 'a')) == ParseStatus::Error);
    CHECK(p.error_status() == 431);
}

void too_many_headers() {
    Parser p;
    std::string raw = "GET / HTTP/1.1\r\nHost: x\r\n";
    for (int i = 0; i < 150; ++i) raw += "X-" + std::to_string(i) + ": v\r\n";
    raw += "\r\n";
    ParserLimits lim;
    lim.max_header_bytes = 64 * 1024;
    Parser p2(lim);
    CHECK(parse(p2, raw) == ParseStatus::Error);
    CHECK(p2.error_status() == 431);
}

void bad_content_length() {
    for (const char* v : {"abc", "-1", "1x", "", "99999999999999999999"}) {
        Parser p;
        CHECK(parse(p, std::string("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: ") + v + "\r\n\r\n") == ParseStatus::Error);
        CHECK(p.error_status() == 400);
    }
}

void conflicting_content_length() {
    Parser p;
    CHECK(parse(p, "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\nContent-Length: 4\r\n\r\nabcd") == ParseStatus::Error);
    CHECK(p.error_status() == 400);
}

void body_too_large() {
    ParserLimits lim;
    lim.max_body_bytes = 10;
    Parser p(lim);
    CHECK(parse(p, "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 11\r\n\r\n") == ParseStatus::Error);
    CHECK(p.error_status() == 413);
}

void post_without_length() {
    Parser p;
    CHECK(parse(p, "POST / HTTP/1.1\r\nHost: x\r\n\r\n") == ParseStatus::Error);
    CHECK(p.error_status() == 411);
}

void chunked_not_supported() {
    Parser p;
    CHECK(parse(p, "POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n") == ParseStatus::Error);
    CHECK(p.error_status() == 501);
}

void error_state_is_sticky() {
    Parser p;
    CHECK(parse(p, "NOPE\r\n\r\n") == ParseStatus::Error);
    CHECK(parse(p, "GET / HTTP/1.1\r\nHost: x\r\n\r\n") == ParseStatus::Error);
}

void keep_alive_semantics() {
    Parser a;
    parse(a, "GET / HTTP/1.1\r\nHost: x\r\n\r\n");
    CHECK(a.request().keep_alive());
    Parser b;
    parse(b, "GET / HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n");
    CHECK(!b.request().keep_alive());
    Parser c;
    parse(c, "GET / HTTP/1.0\r\nConnection: keep-alive\r\n\r\n");
    CHECK(c.request().keep_alive());
}

void expect_100_continue_visible_before_body() {
    Parser p;
    CHECK(parse(p, "PUT /x HTTP/1.1\r\nHost: x\r\nContent-Length: 4\r\nExpect: 100-continue\r\n\r\n") == ParseStatus::Incomplete);
    CHECK(p.headers_complete());
    CHECK(p.request().header("expect") == "100-continue");
}

void binary_garbage_never_crashes() {
    unsigned x = 12345;
    for (int round = 0; round < 300; ++round) {
        Parser p;
        std::string junk;
        for (int i = 0; i < 200; ++i) {
            x = x * 1103515245u + 12345u;
            junk.push_back(static_cast<char>(x >> 16));
        }
        p.feed(junk);
        p.feed("\r\n\r\n");
    }
}

int main() {
    RUN(valid_get);
    RUN(headers_are_case_insensitive_and_trimmed);
    RUN(query_is_split_from_path);
    RUN(path_is_percent_decoded);
    RUN(invalid_percent_encoding);
    RUN(post_with_body);
    RUN(body_arrives_in_pieces);
    RUN(request_delivered_one_byte_at_a_time);
    RUN(partial_header_is_incomplete);
    RUN(pipelined_requests);
    RUN(leading_blank_lines_are_ignored);
    RUN(missing_host_http11);
    RUN(http10_needs_no_host);
    RUN(unsupported_version);
    RUN(garbage_request_line);
    RUN(header_without_colon);
    RUN(header_with_space_in_name);
    RUN(obs_fold_rejected);
    RUN(nul_byte_in_header);
    RUN(oversized_header_block);
    RUN(oversized_header_without_terminator);
    RUN(too_many_headers);
    RUN(bad_content_length);
    RUN(conflicting_content_length);
    RUN(body_too_large);
    RUN(post_without_length);
    RUN(chunked_not_supported);
    RUN(error_state_is_sticky);
    RUN(keep_alive_semantics);
    RUN(expect_100_continue_visible_before_body);
    RUN(binary_garbage_never_crashes);
    std::cout << "parser_test: all passed\n";
    return 0;
}
