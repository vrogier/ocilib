#include <ocilib.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;

/* thread-local so concurrent workers do not ping-pong one cacheline;
   the sink only exists to keep the compiler from optimizing the objects away */
static thread_local volatile const void* g_sink = nullptr;
static volatile std::size_t g_guard = 0;

class DiagnosticDate : public ocilib::core::HandleHolder<OCI_Date*>
{
public:

    void AcquireTransientForBench(OCI_Date* handle, ocilib::core::Handle* parent)
    {
        AcquireTransient(handle, parent);
    }

    /* templated so the benchmark source compiles against both the baseline
       (shared_ptr store parameter) and the optimized (raw pointer) headers */
    template<class StoreT>
    void AcquireWithStoreForBench(OCI_Date* handle, StoreT store)
    {
        Acquire(handle, false, nullptr, store);
    }

    void AcquireWithParentOnlyForBench(OCI_Date* handle, ocilib::core::Handle* parent)
    {
        Acquire(handle, false, parent, nullptr);
    }
};

static std::string Env(const char* name, const char* fallback = "")
{
    const char* value = std::getenv(name);
    return value ? value : fallback;
}

template<class F>
double MeasureOnce(std::size_t iterations, F&& func)
{
    const auto start = Clock::now();

    for (std::size_t i = 0; i < iterations; ++i)
    {
        g_guard = i;
        func();
    }

    const auto end = Clock::now();
    return std::chrono::duration<double, std::nano>(end - start).count() / static_cast<double>(iterations);
}

template<class F>
double MeasureMedian(std::size_t iterations, int repetitions, F&& func)
{
    for (std::size_t i = 0; i < iterations / 10; ++i)
    {
        g_guard = i;
        func();
    }

    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(repetitions));

    for (int r = 0; r < repetitions; ++r)
    {
        samples.push_back(MeasureOnce(iterations, func));
    }

    std::sort(samples.begin(), samples.end());
    return samples[samples.size() / 2];
}

struct PairResult
{
    std::string name;
    double rawNs;
    double cppNs;
};

struct ConcurrentResult
{
    double nsPerOperation = 0.0;
    int failures = 0;
};

template<class F>
ConcurrentResult RunConcurrentWorkers(int threadCount, std::size_t iterationsPerThread, F&& worker)
{
    std::atomic<int> started{ 0 };
    std::atomic<int> failures{ 0 };
    std::atomic<bool> go{ false };
    std::vector<std::thread> threads;
    threads.reserve(static_cast<std::size_t>(threadCount));

    for (int t = 0; t < threadCount; ++t)
    {
        threads.emplace_back([&, t]
        {
            try
            {
                worker(t, iterationsPerThread, started, go, failures);
            }
            catch (...)
            {
                ++failures;
                ++started;
            }
        });
    }

    while (started.load(std::memory_order_acquire) < threadCount)
    {
        std::this_thread::yield();
    }

    const auto start = Clock::now();
    go.store(true, std::memory_order_release);

    for (auto& thread : threads)
    {
        thread.join();
    }

    const auto end = Clock::now();
    const double totalOperations = static_cast<double>(threadCount) * static_cast<double>(iterationsPerThread);

    return { std::chrono::duration<double, std::nano>(end - start).count() / totalOperations, failures.load() };
}

static ConcurrentResult MeasureConcurrentRaw(OCI_Environment* env, const std::string& db, const std::string& usr, const std::string& pwd,
                                             int threadCount, std::size_t iterations)
{
    return RunConcurrentWorkers(threadCount, iterations, [&](int, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>& failures)
    {
        volatile const void* localSink = nullptr;
        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        OCI_Connection* con = nullptr;
        OCI_Statement* stmt = nullptr;
        OCI_Resultset* rs = nullptr;

        if (auth && OCI_AuthInfoSetCredentials(auth, usr.c_str(), pwd.c_str()))
        {
            con = OCI_ConnectionCreate(auth, db.c_str());
        }

        if (con)
        {
            stmt = OCI_StatementCreate(con);
        }

        if (stmt && OCI_StatementExecute(stmt, OCI_TEXT("select sysdate from dual")))
        {
            rs = OCI_StatementGetResultset(stmt);

            if (rs && !OCI_ResultsetFetchNext(rs))
            {
                rs = nullptr;
            }
        }

        if (!rs)
        {
            ++failures;
        }

        ++started;

        while (!go.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        if (rs)
        {
            for (std::size_t i = 0; i < count; ++i)
            {
                localSink = OCI_ResultsetGetDate(rs, 0);
            }
        }

        if (stmt) { OCI_StatementFree(stmt); }
        if (con) { OCI_ConnectionFree(con); }
        if (auth) { OCI_AuthInfoFree(auth); }
    });
}

static ConcurrentResult MeasureConcurrentCpp(ocilib::Environment& env, const std::string& db, const std::string& usr, const std::string& pwd,
                                             int threadCount, std::size_t iterations)
{
    return RunConcurrentWorkers(threadCount, iterations, [&](int, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>& failures)
    {
        volatile const void* localSink = nullptr;
        bool ready = false;

        try
        {
            ocilib::Connection con(ocilib::AuthInfo(env, usr, pwd), db);
            ocilib::Statement stmt(con);
            stmt.Execute(OCI_TEXT("select sysdate from dual"));
            auto rs = stmt.GetResultset();
            ready = rs.Next();

            if (!ready)
            {
                ++failures;
            }

            ++started;

            while (!go.load(std::memory_order_acquire))
            {
                std::this_thread::yield();
            }

            if (ready)
            {
                for (std::size_t i = 0; i < count; ++i)
                {
                    ocilib::Date value = rs.Get<ocilib::Date>(0);
                    localSink = static_cast<OCI_Date*>(value);
                }
            }
        }
        catch (...)
        {
            ++failures;
            ++started;

            while (!go.load(std::memory_order_acquire))
            {
                std::this_thread::yield();
            }
        }
    });
}

static double MedianOf(std::vector<double> values);
static std::size_t EnvSize(const char* name, std::size_t fallback);

enum class FetchLoopVariant
{
    RawFetchOnly,
    RawGet,
    CppGet
};

static bool RunFetchLoopRaw(std::size_t rows, FetchLoopVariant variant, const std::string& db, const std::string& usr, const std::string& pwd,
                            const std::string& home, double& elapsedNs)
{
    volatile const void* localSink = nullptr;
    OCI_Environment* env = OCI_EnvironmentCreate(nullptr, nullptr, home.c_str(), OCI_ENV_DEFAULT | OCI_ENV_THREADED);

    if (!env)
    {
        return false;
    }

    OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
    OCI_Connection* con = nullptr;
    OCI_Statement* stmt = nullptr;
    bool ok = false;

    if (auth && OCI_AuthInfoSetCredentials(auth, usr.c_str(), pwd.c_str()))
    {
        con = OCI_ConnectionCreate(auth, db.c_str());
    }

    if (con)
    {
        stmt = OCI_StatementCreate(con);
    }

    if (stmt)
    {
        const std::string sql = "SELECT SYSDATE + LEVEL, LEVEL, SYSTIMESTAMP FROM DUAL CONNECT BY LEVEL <= " + std::to_string(rows);

        OCI_StatementSetFetchSize(stmt, 1000);

        if (OCI_StatementExecute(stmt, sql.c_str()))
        {
            OCI_Resultset* rs = OCI_StatementGetResultset(stmt);

            if (rs)
            {
                const auto start = Clock::now();

                if (variant == FetchLoopVariant::RawFetchOnly)
                {
                    while (OCI_ResultsetFetchNext(rs))
                    {
                        g_guard++;
                    }
                }
                else
                {
                    while (OCI_ResultsetFetchNext(rs))
                    {
                        localSink = OCI_ResultsetGetDate(rs, 0);
                        localSink = OCI_ResultsetGetNumber(rs, 1);
                        localSink = OCI_ResultsetGetTimestamp(rs, 2);
                    }
                }

                elapsedNs = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
                ok = true;
            }
        }
    }

    if (stmt) { OCI_StatementFree(stmt); }
    if (con) { OCI_ConnectionFree(con); }
    if (auth) { OCI_AuthInfoFree(auth); }
    if (env) { OCI_EnvironmentFree(env); }

    return ok;
}

static bool RunFetchLoopCpp(std::size_t rows, const std::string& db, const std::string& usr, const std::string& pwd, const std::string& home,
                            double& elapsedNs)
{
    volatile const void* localSink = nullptr;

    try
    {
        ocilib::Environment env(ocilib::Environment::Default | ocilib::Environment::Threaded, home);
        ocilib::Connection con(ocilib::AuthInfo(env, usr, pwd), db);
        ocilib::Statement stmt(con);
        const std::string sql = "SELECT SYSDATE + LEVEL, LEVEL, SYSTIMESTAMP FROM DUAL CONNECT BY LEVEL <= " + std::to_string(rows);

        stmt.SetFetchSize(1000);
        stmt.Execute(ocilib::ostring(sql.begin(), sql.end()));

        auto rs = stmt.GetResultset();

        const auto start = Clock::now();

        while (rs.Next())
        {
            ocilib::Date d = rs.Get<ocilib::Date>(0);
            ocilib::Number n = rs.Get<ocilib::Number>(1);
            ocilib::Timestamp ts = rs.Get<ocilib::Timestamp>(2);

            localSink = static_cast<OCI_Date*>(d);
            localSink = static_cast<OCI_Number*>(n);
            localSink = static_cast<OCI_Timestamp*>(ts);
        }

        elapsedNs = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
        return true;
    }
    catch (...)
    {
        return false;
    }
}

struct FetchLoopResult
{
    double fetchOnlyNs = 0.0;
    double rawGetNs = 0.0;
    double cppGetNs = 0.0;
};

static bool RunFetchLoopBenchmark(const std::string& db, const std::string& usr, const std::string& pwd, const std::string& home)
{
    const std::size_t rows = EnvSize("OCILIB_BENCH_FETCH_ROWS", 10000);
    constexpr int repetitions = 5;
    std::vector<double> fetchOnlySamples;
    std::vector<double> rawGetSamples;
    std::vector<double> cppGetSamples;

    for (int r = 0; r < repetitions; ++r)
    {
        double fetchOnlyNs = 0.0;
        double rawGetNs = 0.0;
        double cppGetNs = 0.0;

        const bool rawFirst = (r % 2) == 0;
        bool ok = true;

        if (rawFirst)
        {
            ok = RunFetchLoopRaw(rows, FetchLoopVariant::RawFetchOnly, db, usr, pwd, home, fetchOnlyNs)
              && RunFetchLoopRaw(rows, FetchLoopVariant::RawGet, db, usr, pwd, home, rawGetNs)
              && RunFetchLoopCpp(rows, db, usr, pwd, home, cppGetNs);
        }
        else
        {
            ok = RunFetchLoopCpp(rows, db, usr, pwd, home, cppGetNs)
              && RunFetchLoopRaw(rows, FetchLoopVariant::RawFetchOnly, db, usr, pwd, home, fetchOnlyNs)
              && RunFetchLoopRaw(rows, FetchLoopVariant::RawGet, db, usr, pwd, home, rawGetNs);
        }

        if (!ok)
        {
            std::cerr << "fetch-loop benchmark setup failed\n";
            return false;
        }

        fetchOnlySamples.push_back(fetchOnlyNs);
        rawGetSamples.push_back(rawGetNs);
        cppGetSamples.push_back(cppGetNs);
    }

    const FetchLoopResult median
    {
        MedianOf(std::move(fetchOnlySamples)),
        MedianOf(std::move(rawGetSamples)),
        MedianOf(std::move(cppGetSamples))
    };

    const double rowsD = static_cast<double>(rows);
    const double accesses = rowsD * 3.0;
    const double deltaNs = (median.cppGetNs - median.rawGetNs);
    const double perRowNs = deltaNs / rowsD;
    const double perAccessNs = deltaNs / accesses;

    std::cout << "\nfetch-loop benchmark (" << rows << " rows x 3 columns; median total ms; delta ns)\n";
    std::cout << std::left << std::setw(34) << "variant"
              << std::right << std::setw(14) << "total ms" << '\n';
    std::cout << std::left << std::setw(34) << "raw C fetch only"
              << std::right << std::fixed << std::setprecision(3) << std::setw(14) << (median.fetchOnlyNs / 1000000.0) << '\n';
    std::cout << std::left << std::setw(34) << "raw C fetch + 3 getters"
              << std::right << std::fixed << std::setprecision(3) << std::setw(14) << (median.rawGetNs / 1000000.0) << '\n';
    std::cout << std::left << std::setw(34) << "C++ fetch + 3 Get<T>"
              << std::right << std::fixed << std::setprecision(3) << std::setw(14) << (median.cppGetNs / 1000000.0) << '\n';
    std::cout << std::fixed << std::setprecision(1)
              << "  C++ - raw delta per row:    " << perRowNs << " ns\n"
              << "  C++ - raw delta per access: " << perAccessNs << " ns\n";

    return true;
}

static ConcurrentResult MeasureConcurrentOwnedRaw(OCI_Environment* env, int threadCount, std::size_t iterations)
{
    return RunConcurrentWorkers(threadCount, iterations, [&](int, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>&)
    {
        ++started;

        while (!go.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            OCI_Date* value = OCI_DateCreate(env);
            g_sink = value;

            if (value)
            {
                OCI_DateFree(value);
            }
        }
    });
}

static ConcurrentResult MeasureConcurrentOwnedCpp(ocilib::Environment& env, int threadCount, std::size_t iterations)
{
    return RunConcurrentWorkers(threadCount, iterations, [&](int, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>& failures)
    {
        try
        {
            ++started;

            while (!go.load(std::memory_order_acquire))
            {
                std::this_thread::yield();
            }

            for (std::size_t i = 0; i < count; ++i)
            {
                ocilib::Date value(env, true);
                g_sink = static_cast<OCI_Date*>(value);
            }
        }
        catch (...)
        {
            ++failures;
        }
    });
}

/* private-environment variants: each worker uses its own environment, created
   before the timed gate. On a shared environment the OCI allocation path
   anti-scales regardless of the C++ layer (pure-C probe), so only per-thread
   environments expose the C++-side contention itself. */
/* per-thread-environment rows: the environments are created sequentially before the
   workers start and destroyed after the join, so construction/teardown (documented as
   not thread safe) never overlaps and never falls inside the timed window. Each thread
   has its own parent, so these rows measure UNSHARED scaling only; shared-parent
   contention is measured by the parent-link rows below */
static ConcurrentResult MeasureConcurrentOwnedRawPrivateEnv(const std::vector<OCI_Environment*>& envs, int threadCount, std::size_t iterations)
{
    return RunConcurrentWorkers(threadCount, iterations, [&](int t, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>&)
    {
        OCI_Environment* env = envs[static_cast<std::size_t>(t)];

        ++started;

        while (!go.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            OCI_Date* value = OCI_DateCreate(env);
            g_sink = value;

            if (value)
            {
                OCI_DateFree(value);
            }
        }
    });
}

static ConcurrentResult MeasureConcurrentOwnedCppPrivateEnv(const std::vector<std::unique_ptr<ocilib::Environment> >& envs, int threadCount, std::size_t iterations)
{
    return RunConcurrentWorkers(threadCount, iterations, [&](int t, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>&)
    {
        auto& env = *envs[static_cast<std::size_t>(t)];

        ++started;

        while (!go.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            ocilib::Date value(env, true);
            g_sink = static_cast<OCI_Date*>(value);
        }
    });
}

/* C++ parent link/unlink with NO OCI work in the timed loop: each thread acquires a
   transient control on its own pre-created OCI_Date, parented to a C++ control, and drops
   it (control allocation + store insert/remove + parent child link/unlink). With
   sharedParent every thread links into the same parent (the environment control, as for
   every environment-created scalar); otherwise each thread uses its own environment */
static ConcurrentResult MeasureConcurrentParentLink(const std::vector<std::unique_ptr<ocilib::Environment> >& envs, bool sharedParent,
                                                    bool parentOnly, int threadCount, std::size_t iterations)
{
    std::vector<OCI_Date*> dates(static_cast<std::size_t>(threadCount), nullptr);
    std::vector<ocilib::core::Handle*> parents(static_cast<std::size_t>(threadCount), nullptr);

    for (int t = 0; t < threadCount; ++t)
    {
        auto& env = *envs[sharedParent ? 0 : static_cast<std::size_t>(t)];

        dates[static_cast<std::size_t>(t)]   = OCI_DateCreate(env.GetHandle());
        parents[static_cast<std::size_t>(t)] = ocilib::core::HandleStore::ResolveControl(env.GetHandle());
    }

    const auto result = RunConcurrentWorkers(threadCount, iterations, [&](int t, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>&)
    {
        OCI_Date* handle = dates[static_cast<std::size_t>(t)];
        ocilib::core::Handle* parent = parents[static_cast<std::size_t>(t)];

        ++started;

        while (!go.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            DiagnosticDate value;

            if (parentOnly)
            {
                value.AcquireWithParentOnlyForBench(handle, parent);
            }
            else
            {
                value.AcquireTransientForBench(handle, parent);
            }

            g_sink = static_cast<OCI_Date*>(value);
        }
    });

    for (auto* date : dates)
    {
        if (date)
        {
            OCI_DateFree(date);
        }
    }

    return result;
}

static ConcurrentResult MeasureConcurrentCloneRaw(OCI_Environment* env, int threadCount, std::size_t iterations)
{
    return RunConcurrentWorkers(threadCount, iterations, [&](int, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>&)
    {
        OCI_Date* src = OCI_DateCreate(env);
        OCI_DateSysDate(src);

        ++started;

        while (!go.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            OCI_Date* value = OCI_DateClone(src);
            g_sink = value;

            if (value)
            {
                OCI_DateFree(value);
            }
        }

        if (src)
        {
            OCI_DateFree(src);
        }
    });
}

static ConcurrentResult MeasureConcurrentCloneCpp(ocilib::Environment& env, int threadCount, std::size_t iterations)
{
    return RunConcurrentWorkers(threadCount, iterations, [&](int, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>& failures)
    {
        try
        {
            ocilib::Date src = ocilib::Date::SysDate(env);

            ++started;

            while (!go.load(std::memory_order_acquire))
            {
                std::this_thread::yield();
            }

            for (std::size_t i = 0; i < count; ++i)
            {
                ocilib::Date value = src.Clone();
                g_sink = static_cast<OCI_Date*>(value);
            }
        }
        catch (...)
        {
            ++failures;
        }
    });
}

struct MassResult
{
    bool ok = false;
    double createDatesNs = 0.0;
    double createLobsNs = 0.0;
    double connectionTeardownNs = 0.0;
    double lobShellCleanupNs = 0.0;
    double environmentTeardownNs = 0.0;
    double dateShellCleanupNs = 0.0;

    double CreateNs() const { return createDatesNs + createLobsNs; }
    double TeardownNs() const { return connectionTeardownNs + lobShellCleanupNs + environmentTeardownNs + dateShellCleanupNs; }
    double GlobalNs() const { return CreateNs() + TeardownNs(); }
};

static double ElapsedNs(Clock::time_point start, Clock::time_point end)
{
    return std::chrono::duration<double, std::nano>(end - start).count();
}

static void Checkpoint(const char* label)
{
    static const auto t0 = Clock::now();
    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    std::cerr << "[ckpt " << std::fixed << std::setprecision(0) << ms << " ms] " << label << '\n';
}

static std::size_t EnvSize(const char* name, std::size_t fallback)
{
    const char* value = std::getenv(name);
    return value ? static_cast<std::size_t>(std::strtoull(value, nullptr, 10)) : fallback;
}

static bool EnvFlag(const char* name)
{
    const char* value = std::getenv(name);

    if (!value || !*value || !std::strcmp(value, "0") || !std::strcmp(value, "false") || !std::strcmp(value, "no"))
    {
        return false;
    }

    return true;
}

static MassResult MeasureMassRaw(std::size_t count, const std::string& db, const std::string& usr, const std::string& pwd, const std::string& home)
{
    MassResult result;
    OCI_Environment* env = OCI_EnvironmentCreate(nullptr, nullptr, home.c_str(), OCI_ENV_DEFAULT | OCI_ENV_THREADED);

    if (!env)
    {
        return result;
    }

    OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
    OCI_Connection* con = nullptr;

    if (auth && OCI_AuthInfoSetCredentials(auth, usr.c_str(), pwd.c_str()))
    {
        con = OCI_ConnectionCreate(auth, db.c_str());
    }

    if (!con)
    {
        if (auth) { OCI_AuthInfoFree(auth); }
        OCI_EnvironmentFree(env);
        return result;
    }

    std::vector<OCI_Date*> dates;
    std::vector<OCI_Lob*> lobs;
    dates.reserve(count);
    lobs.reserve(count);

    auto start = Clock::now();

    for (std::size_t i = 0; i < count; ++i)
    {
        dates.push_back(OCI_DateCreate(env));
    }

    result.createDatesNs = ElapsedNs(start, Clock::now());
    start = Clock::now();

    for (std::size_t i = 0; i < count; ++i)
    {
        lobs.push_back(OCI_LobCreate(con, OCI_CLOB));
    }

    result.createLobsNs = ElapsedNs(start, Clock::now());

    start = Clock::now();

    for (OCI_Lob* lob : lobs)
    {
        if (lob)
        {
            OCI_LobFree(lob);
        }
    }

    OCI_ConnectionFree(con);
    result.connectionTeardownNs = ElapsedNs(start, Clock::now());

    start = Clock::now();
    lobs.clear();
    result.lobShellCleanupNs = ElapsedNs(start, Clock::now());

    OCI_AuthInfoFree(auth);

    start = Clock::now();

    for (OCI_Date* date : dates)
    {
        if (date)
        {
            OCI_DateFree(date);
        }
    }

    OCI_EnvironmentFree(env);
    result.environmentTeardownNs = ElapsedNs(start, Clock::now());

    start = Clock::now();
    dates.clear();
    result.dateShellCleanupNs = ElapsedNs(start, Clock::now());

    result.ok = true;
    return result;
}

static MassResult MeasureMassCpp(std::size_t count, const std::string& db, const std::string& usr, const std::string& pwd, const std::string& home)
{
    MassResult result;
    auto env = std::make_unique<ocilib::Environment>(ocilib::Environment::Default | ocilib::Environment::Threaded, home);
    auto auth = std::make_unique<ocilib::AuthInfo>(*env, usr, pwd);
    ocilib::Connection con(*auth, db);
    std::vector<ocilib::Date> dates;
    std::vector<ocilib::Clob> lobs;
    dates.reserve(count);
    lobs.reserve(count);

    auto start = Clock::now();

    for (std::size_t i = 0; i < count; ++i)
    {
        dates.emplace_back(*env, true);
    }

    result.createDatesNs = ElapsedNs(start, Clock::now());
    start = Clock::now();

    for (std::size_t i = 0; i < count; ++i)
    {
        lobs.emplace_back(con);
    }

    result.createLobsNs = ElapsedNs(start, Clock::now());

    start = Clock::now();
    con = ocilib::Connection();
    result.connectionTeardownNs = ElapsedNs(start, Clock::now());

    start = Clock::now();
    lobs.clear();
    result.lobShellCleanupNs = ElapsedNs(start, Clock::now());

    auth.reset();

    start = Clock::now();
    env.reset();
    result.environmentTeardownNs = ElapsedNs(start, Clock::now());

    start = Clock::now();
    dates.clear();
    result.dateShellCleanupNs = ElapsedNs(start, Clock::now());

    result.ok = true;
    return result;
}

/* Noise is strictly additive: interference can only make a measurement
   slower, never faster. The minimum across repetitions therefore converges
   to the true cost, while the median averages noise in on a busy machine. */
static double MedianOf(std::vector<double> values)
{
    std::sort(values.begin(), values.end());
    return values.front();
}

static MassResult MedianMassResults(const std::vector<MassResult>& results)
{
    if (results.empty())
    {
        return {};
    }

    const auto field = [&](double MassResult::* member)
    {
        std::vector<double> values;
        values.reserve(results.size());

        for (const auto& result : results)
        {
            values.push_back(result.*member);
        }

        return MedianOf(std::move(values));
    };

    MassResult median;
    median.ok = true;
    median.createDatesNs = field(&MassResult::createDatesNs);
    median.createLobsNs = field(&MassResult::createLobsNs);
    median.connectionTeardownNs = field(&MassResult::connectionTeardownNs);
    median.lobShellCleanupNs = field(&MassResult::lobShellCleanupNs);
    median.environmentTeardownNs = field(&MassResult::environmentTeardownNs);
    median.dateShellCleanupNs = field(&MassResult::dateShellCleanupNs);
    return median;
}

template<class F>
static MassResult MeasureMassMedian(int repetitions, F&& measurement)
{
    std::vector<MassResult> results;
    results.reserve(static_cast<std::size_t>(repetitions));

    for (int r = 0; r < repetitions; ++r)
    {
        results.push_back(measurement());

        if (!results.back().ok)
        {
            return results.back();
        }
    }

    const auto field = [&](double MassResult::* member)
    {
        std::vector<double> values;
        values.reserve(results.size());

        for (const auto& result : results)
        {
            values.push_back(result.*member);
        }

        return MedianOf(std::move(values));
    };

    MassResult median;
    median.ok = true;
    median.createDatesNs = field(&MassResult::createDatesNs);
    median.createLobsNs = field(&MassResult::createLobsNs);
    median.connectionTeardownNs = field(&MassResult::connectionTeardownNs);
    median.lobShellCleanupNs = field(&MassResult::lobShellCleanupNs);
    median.environmentTeardownNs = field(&MassResult::environmentTeardownNs);
    median.dateShellCleanupNs = field(&MassResult::dateShellCleanupNs);
    return median;
}

static void PrintMassPhase(const char* name, double rawNs, double cppNs, std::size_t count)
{
    const double deltaNs = cppNs - rawNs;

    std::cout << std::left << std::setw(34) << name
              << std::right << std::fixed << std::setprecision(3)
              << std::setw(14) << (rawNs / 1000000.0)
              << std::setw(14) << (cppNs / 1000000.0)
              << std::setw(14) << (deltaNs / 1000000.0)
              << std::setw(14) << (deltaNs / static_cast<double>(count)) << '\n';
}

static void PrintMassComparison(const MassResult& raw, const MassResult& cpp, std::size_t count)
{
    std::cout << "\nmass ownership-tree benchmark (" << count << " DATE values + " << count << " temporary CLOBs; median phase ms; delta ns/object)\n";
    std::cout << std::left << std::setw(34) << "phase"
              << std::right << std::setw(14) << "raw C ms"
              << std::setw(14) << "C++ ms"
              << std::setw(14) << "delta ms"
              << std::setw(14) << "delta ns/obj" << '\n';

    PrintMassPhase("DATE creation", raw.createDatesNs, cpp.createDatesNs, count);
    PrintMassPhase("CLOB creation", raw.createLobsNs, cpp.createLobsNs, count);
    PrintMassPhase("connection teardown + CLOBs", raw.connectionTeardownNs, cpp.connectionTeardownNs, count);
    PrintMassPhase("CLOB shell cleanup", raw.lobShellCleanupNs, cpp.lobShellCleanupNs, count);
    PrintMassPhase("environment teardown + DATEs", raw.environmentTeardownNs, cpp.environmentTeardownNs, count);
    PrintMassPhase("DATE shell cleanup", raw.dateShellCleanupNs, cpp.dateShellCleanupNs, count);
    PrintMassPhase("all creation", raw.CreateNs(), cpp.CreateNs(), count * 2);
    PrintMassPhase("all teardown", raw.TeardownNs(), cpp.TeardownNs(), count * 2);
    PrintMassPhase("global child lifetime", raw.GlobalNs(), cpp.GlobalNs(), count * 2);
}

static std::string SingleLine(std::string value)
{
    for (char& ch : value)
    {
        if (ch == '\r' || ch == '\n')
        {
            ch = ' ';
        }
    }

    return value;
}

static bool RunMassBenchmark(const std::string& db, const std::string& usr, const std::string& pwd, const std::string& home)
{
    const std::size_t massCount = EnvSize("OCILIB_BENCH_OBJECT_COUNT", 1000);
    const int massRepetitions = static_cast<int>(EnvSize("OCILIB_BENCH_MASS_REPETITIONS", 3));
    std::vector<MassResult> rawResults;
    std::vector<MassResult> cppResults;
    rawResults.reserve(static_cast<std::size_t>(massRepetitions));
    cppResults.reserve(static_cast<std::size_t>(massRepetitions));

    for (int r = 0; r < massRepetitions; ++r)
    {
        if ((r % 2) == 0)
        {
            rawResults.push_back(MeasureMassRaw(massCount, db, usr, pwd, home));
            cppResults.push_back(MeasureMassCpp(massCount, db, usr, pwd, home));
        }
        else
        {
            cppResults.push_back(MeasureMassCpp(massCount, db, usr, pwd, home));
            rawResults.push_back(MeasureMassRaw(massCount, db, usr, pwd, home));
        }
    }

    const auto allOk = [](const std::vector<MassResult>& results)
    {
        return std::all_of(results.begin(), results.end(), [](const MassResult& result) { return result.ok; });
    };

    if (!allOk(rawResults) || !allOk(cppResults))
    {
        std::cerr << "mass benchmark setup failed\n";
        return false;
    }

    PrintMassComparison(MedianMassResults(rawResults), MedianMassResults(cppResults), massCount);
    return true;
}

static bool EnableHighPriority()
{
#if defined(_WIN32)
    if (EnvFlag("OCILIB_BENCH_HIGH_PRIORITY"))
    {
        return SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS) != 0;
    }
#endif

    return false;
}

static void PrintResult(const PairResult& result)
{
    const double overhead = result.cppNs - result.rawNs;
    const double ratio = result.rawNs > 0.01 ? result.cppNs / result.rawNs : 0.0;

    std::cout << std::left << std::setw(34) << result.name
              << std::right << std::fixed << std::setprecision(1)
              << std::setw(12) << result.rawNs
              << std::setw(12) << result.cppNs
              << std::setw(12) << overhead
              << std::setw(10) << ratio << '\n';
}

int main()
{
    try
    {
        const bool highPriority = EnableHighPriority();
        const std::string db = Env("OCILIB_TEST_DB");
        const std::string usr = Env("OCILIB_TEST_USR");
        const std::string pwd = Env("OCILIB_TEST_PWD");
        const std::string home = Env("OCILIB_TEST_HOME");

        if (db.empty() || usr.empty() || pwd.empty())
        {
            std::cerr << "OCILIB_TEST_DB/USR/PWD are required\n";
            return 2;
        }

        constexpr std::size_t transientIterations = 100000;
        constexpr std::size_t ownedIterations = 30000;
        constexpr int repetitions = 7;

        Checkpoint("BEFORE rawEnv create");
        OCI_Environment* rawEnv = OCI_EnvironmentCreate(nullptr, nullptr, home.c_str(), OCI_ENV_DEFAULT | OCI_ENV_THREADED);
        if (!rawEnv)
        {
            std::cerr << "raw environment creation failed\n";
            return 3;
        }

        OCI_AuthInfo* rawAuth = OCI_AuthInfoCreate(rawEnv);
        OCI_AuthInfoSetCredentials(rawAuth, usr.c_str(), pwd.c_str());
        OCI_Connection* rawCon = OCI_ConnectionCreate(rawAuth, db.c_str());
        OCI_Statement* rawStmt = rawCon ? OCI_StatementCreate(rawCon) : nullptr;

        if (!rawStmt || !OCI_StatementExecute(rawStmt, OCI_TEXT("select sysdate from dual")))
        {
            std::cerr << "raw query setup failed\n";
            return 4;
        }

        OCI_Resultset* rawRs = OCI_StatementGetResultset(rawStmt);
        if (!rawRs || !OCI_ResultsetFetchNext(rawRs))
        {
            std::cerr << "raw fetch setup failed\n";
            return 5;
        }

        Checkpoint("raw setup done");
        ocilib::Environment cppEnv(ocilib::Environment::Default | ocilib::Environment::Threaded, home);
        ocilib::Connection cppCon(ocilib::AuthInfo(cppEnv, usr, pwd), db);
        ocilib::Statement cppStmt(cppCon);
        cppStmt.Execute(OCI_TEXT("select sysdate from dual"));
        auto cppRs = cppStmt.GetResultset();

        if (!cppRs.Next())
        {
            std::cerr << "C++ fetch setup failed\n";
            return 6;
        }

        /* diagnostic resultset on the C++ connection, never wrapped in C++:
           its handles resolve the real environment store but are never
           pinned, so the decomposition below measures the uncached machinery
           path even though resultsets now pin their transient children */
        OCI_Statement* diagStmt = OCI_StatementCreate(static_cast<OCI_Connection*>(cppCon));
        OCI_Resultset* diagRs = nullptr;

        if (!diagStmt || !OCI_StatementExecute(diagStmt, OCI_TEXT("select sysdate from dual"))
            || !(diagRs = OCI_StatementGetResultset(diagStmt)) || !OCI_ResultsetFetchNext(diagRs))
        {
            std::cerr << "diagnostic query setup failed" << "\n";
            return 7;
        }

        OCI_Date* rawSrc = OCI_DateCreate(rawEnv);
        OCI_DateSysDate(rawSrc);
        auto cppSrc = ocilib::Date::SysDate(cppEnv);

        Checkpoint("cpp setup done");
        /* warmup: first use of the OCI memory manager, the CRT heap, the
           handle store and the thread machinery pays one-time costs (memory
           pool initialization, lazy page-in, DLL working-set growth) that
           would otherwise contaminate the earliest measurements. Exercise
           every measured path once, then discard. */
        {
            for (int i = 0; i < 2000; ++i)
            {
                OCI_Date* d = OCI_DateCreate(rawEnv);
                OCI_DateFree(d);
            }

            Checkpoint("w1 raw create done");
            for (int i = 0; i < 2000; ++i)
            {
                OCI_Date* c = OCI_DateClone(rawSrc);
                OCI_DateFree(c);
            }

            Checkpoint("w2 raw clone done");
            for (int i = 0; i < 2000; ++i)
            {
                ocilib::Date d(cppEnv, true);
            }

            Checkpoint("w3 cpp create done");
            for (int i = 0; i < 2000; ++i)
            {
                auto c = cppSrc.Clone();
            }

            Checkpoint("w4 cpp clone done");
            for (int i = 0; i < 5000; ++i)
            {
                ocilib::Date d = cppRs.Get<ocilib::Date>(0);
                g_sink = static_cast<const void*>(static_cast<OCI_Date*>(d));
            }

            Checkpoint("w5 transient done");
            for (int i = 0; i < 2000; ++i)
            {
                auto copy = cppCon;
            }

            /* thread creation and synchronization primitives */
            Checkpoint("w6 copy done");
            RunConcurrentWorkers(4, 200, [&](int, std::size_t count, std::atomic<int>& started, std::atomic<bool>& go, std::atomic<int>&)
            {
                ++started;

                while (!go.load(std::memory_order_acquire))
                {
                    std::this_thread::yield();
                }

                for (std::size_t i = 0; i < count; ++i)
                {
                    ocilib::Date d(cppEnv, true);
                }
            });

            /* server roundtrip pass: statement execution and row fetching
               through both APIs */
            Checkpoint("w7 concurrent done");
            double warmNs = 0.0;
            RunFetchLoopRaw(500, FetchLoopVariant::RawGet, db, usr, pwd, home, warmNs);
            RunFetchLoopCpp(500, db, usr, pwd, home, warmNs);
        }

        Checkpoint("warmup done");
        std::cout << "benchmark environment\n";
        std::cout << "  process priority:                     " << (highPriority ? "high" : "normal") << '\n';
#if defined(_MSC_VER)
        std::cout << "  compiler: MSVC " << _MSC_FULL_VER << '\n';
#else
        std::cout << "  compiler: non-MSVC\n";
#endif
        std::cout << "  Oracle client compile-time headers: "
                  << cppEnv.GetCompileMajorVersion() << '.' << cppEnv.GetCompileMinorVersion() << '.' << cppEnv.GetCompileRevisionVersion() << '\n'
                  << "  Oracle client runtime library:      "
                  << cppEnv.GetRuntimeMajorVersion() << '.' << cppEnv.GetRuntimeMinorVersion() << '.' << cppEnv.GetRuntimeRevisionVersion() << '\n'
                  << "  Oracle server:                      " << SingleLine(cppCon.GetServerVersion()) << '\n'
                  << "  database:                           " << db << " as " << usr << '\n'
                  << "  sizeof(HandleControl<OCI_Date*>):   " << sizeof(ocilib::core::HandleControl<OCI_Date*>) << "\n\n";

        if (EnvFlag("OCILIB_BENCH_MASS_ONLY"))
        {
            const bool massOk = RunMassBenchmark(db, usr, pwd, home);

            OCI_DateFree(rawSrc);
            OCI_StatementFree(rawStmt);
            OCI_ConnectionFree(rawCon);
            OCI_AuthInfoFree(rawAuth);
            OCI_EnvironmentFree(rawEnv);

            return massOk ? 0 : 7;
        }

        Checkpoint("setup+warmup done");
        std::vector<PairResult> results;

        results.push_back
        ({
            "transient DATE resultset access",
            MeasureMedian(transientIterations, repetitions, [&]
            {
                const OCI_Date* value = OCI_ResultsetGetDate(rawRs, 0);
                g_sink = value;
            }),
            MeasureMedian(transientIterations, repetitions, [&]
            {
                ocilib::Date value = cppRs.Get<ocilib::Date>(0);
                g_sink = static_cast<OCI_Date*>(value);
            })
        });

        results.push_back
        ({
            "owned DATE create/free",
            MeasureMedian(ownedIterations, repetitions, [&]
            {
                OCI_Date* value = OCI_DateCreate(rawEnv);
                g_sink = value;

                if (value)
                {
                    OCI_DateFree(value);
                }
            }),
            MeasureMedian(ownedIterations, repetitions, [&]
            {
                ocilib::Date value(cppEnv, true);
                g_sink = static_cast<OCI_Date*>(value);
            })
        });

        results.push_back
        ({
            "DATE clone/free",
            MeasureMedian(ownedIterations, repetitions, [&]
            {
                OCI_Date* value = OCI_DateClone(rawSrc);
                g_sink = value;

                if (value)
                {
                    OCI_DateFree(value);
                }
            }),
            MeasureMedian(ownedIterations, repetitions, [&]
            {
                ocilib::Date value = cppSrc.Clone();
                g_sink = static_cast<OCI_Date*>(value);
            })
        });

        results.push_back
        ({
            "shared CONNECTION copy/destroy",
            MeasureMedian(transientIterations, repetitions, [&]
            {
                g_sink = rawCon;
            }),
            MeasureMedian(transientIterations, repetitions, [&]
            {
                ocilib::Connection copy = cppCon;
                g_sink = static_cast<OCI_Connection*>(copy);
            })
        });

        const double rawTransientAccessNs = MeasureMedian(transientIterations, repetitions, [&]
        {
            const OCI_Date* value = OCI_ResultsetGetDate(rawRs, 0);
            g_sink = value;
        });

        const double controlOnlyDiagnosticNs = MeasureMedian(transientIterations, repetitions, [&]
        {
            DiagnosticDate value;
            value.AcquireTransientForBench(ocilib::core::Check(OCI_ResultsetGetDate(rawRs, 0)), nullptr);
            g_sink = static_cast<OCI_Date*>(value);
        });

        const double storeOnlyDiagnosticNs = MeasureMedian(transientIterations, repetitions, [&]
        {
            DiagnosticDate value;
            value.AcquireTransientForBench(ocilib::core::Check(OCI_ResultsetGetDate(diagRs, 0)), nullptr);
            g_sink = static_cast<OCI_Date*>(value);
        });

        auto cppStore = ocilib::core::HandleStore::ResolveStore(nullptr, static_cast<ocilib::AnyPointer>(OCI_ResultsetGetDate(diagRs, 0)));

        const double storePreResolvedDiagnosticNs = MeasureMedian(transientIterations, repetitions, [&]
        {
            DiagnosticDate value;
            value.AcquireWithStoreForBench(ocilib::core::Check(OCI_ResultsetGetDate(diagRs, 0)), cppStore);
            g_sink = static_cast<OCI_Date*>(value);
        });

        /* the parent stages use the statement control: every resultset
           control pins its children now, and statements do not pin. The
           parent-link machinery cost is independent of the parent type */
        const double parentOnlyDiagnosticNs = MeasureMedian(transientIterations, repetitions, [&]
        {
            DiagnosticDate value;
            value.AcquireWithParentOnlyForBench(ocilib::core::Check(OCI_ResultsetGetDate(diagRs, 0)), cppStmt.GetHandle());
            g_sink = static_cast<OCI_Date*>(value);
        });

        const double fullTransientDiagnosticNs = MeasureMedian(transientIterations, repetitions, [&]
        {
            DiagnosticDate value;
            value.AcquireTransientForBench(ocilib::core::Check(OCI_ResultsetGetDate(diagRs, 0)), cppStmt.GetHandle());
            g_sink = static_cast<OCI_Date*>(value);
        });

        std::cout << "iterations transient=" << transientIterations
                  << " owned=" << ownedIterations
                  << " repetitions=" << repetitions << " (median ns/op)\n";
        std::cout << std::left << std::setw(34) << "case"
                  << std::right << std::setw(12) << "raw C"
                  << std::setw(12) << "C++ RAII"
                  << std::setw(12) << "overhead"
                  << std::setw(10) << "ratio" << '\n';

        for (const auto& result : results)
        {
            PrintResult(result);
        }

        Checkpoint("per-op table done");
        if (!RunFetchLoopBenchmark(db, usr, pwd, home))
        {
            return 8;
        }

        Checkpoint("fetchloop done");
        if (!RunMassBenchmark(db, usr, pwd, home))
        {
            return 7;
        }

        Checkpoint("mass done");
        constexpr std::size_t concurrentIterations = 100000;
        constexpr int concurrentThreads = 4;

        const auto measureConcurrentMedian = [](auto&& measurement)
        {
            std::vector<double> samples;
            int failures = 0;

            for (int r = 0; r < 3; ++r)
            {
                const auto result = measurement();
                samples.push_back(result.nsPerOperation);
                failures += result.failures;
            }

            std::sort(samples.begin(), samples.end());
            return ConcurrentResult{ samples[samples.size() / 2], failures };
        };

        const auto concurrentRaw1 = measureConcurrentMedian([&] { return MeasureConcurrentRaw(rawEnv, db, usr, pwd, 1, concurrentIterations); });
        const auto concurrentCpp1 = measureConcurrentMedian([&] { return MeasureConcurrentCpp(cppEnv, db, usr, pwd, 1, concurrentIterations); });
        const auto concurrentRaw4 = measureConcurrentMedian([&] { return MeasureConcurrentRaw(rawEnv, db, usr, pwd, concurrentThreads, concurrentIterations); });
        const auto concurrentCpp4 = measureConcurrentMedian([&] { return MeasureConcurrentCpp(cppEnv, db, usr, pwd, concurrentThreads, concurrentIterations); });

        constexpr std::size_t concurrentOwnedIterations = 30000;

        const auto concurrentOwnedRaw1 = measureConcurrentMedian([&] { return MeasureConcurrentOwnedRaw(rawEnv, 1, concurrentOwnedIterations); });
        const auto concurrentOwnedCpp1 = measureConcurrentMedian([&] { return MeasureConcurrentOwnedCpp(cppEnv, 1, concurrentOwnedIterations); });
        const auto concurrentOwnedRaw4 = measureConcurrentMedian([&] { return MeasureConcurrentOwnedRaw(rawEnv, concurrentThreads, concurrentOwnedIterations); });
        const auto concurrentOwnedCpp4 = measureConcurrentMedian([&] { return MeasureConcurrentOwnedCpp(cppEnv, concurrentThreads, concurrentOwnedIterations); });

        std::vector<OCI_Environment*> privateRawEnvs;
        std::vector<std::unique_ptr<ocilib::Environment> > privateCppEnvs;

        for (int t = 0; t < concurrentThreads; ++t)
        {
            privateRawEnvs.push_back(ocilib::core::Check(OCI_EnvironmentCreate(nullptr, nullptr, home.c_str(), OCI_ENV_DEFAULT | OCI_ENV_THREADED)));
            privateCppEnvs.push_back(std::make_unique<ocilib::Environment>(ocilib::Environment::Default | ocilib::Environment::Threaded, home));
        }

        const auto concurrentOwnedRaw4Private = measureConcurrentMedian([&] { return MeasureConcurrentOwnedRawPrivateEnv(privateRawEnvs, concurrentThreads, concurrentOwnedIterations); });
        const auto concurrentOwnedCpp4Private = measureConcurrentMedian([&] { return MeasureConcurrentOwnedCppPrivateEnv(privateCppEnvs, concurrentThreads, concurrentOwnedIterations); });

        constexpr std::size_t parentLinkIterations = 100000;

        const auto parentLink1        = measureConcurrentMedian([&] { return MeasureConcurrentParentLink(privateCppEnvs, true,  false, 1, parentLinkIterations); });
        const auto parentLink4Shared  = measureConcurrentMedian([&] { return MeasureConcurrentParentLink(privateCppEnvs, true,  false, concurrentThreads, parentLinkIterations); });
        const auto parentLink4Private = measureConcurrentMedian([&] { return MeasureConcurrentParentLink(privateCppEnvs, false, false, concurrentThreads, parentLinkIterations); });
        const auto parentOnly1        = measureConcurrentMedian([&] { return MeasureConcurrentParentLink(privateCppEnvs, true,  true,  1, parentLinkIterations); });
        const auto parentOnly4Shared  = measureConcurrentMedian([&] { return MeasureConcurrentParentLink(privateCppEnvs, true,  true,  concurrentThreads, parentLinkIterations); });
        const auto parentOnly4Private = measureConcurrentMedian([&] { return MeasureConcurrentParentLink(privateCppEnvs, false, true,  concurrentThreads, parentLinkIterations); });

        privateCppEnvs.clear();

        for (auto* env : privateRawEnvs)
        {
            OCI_EnvironmentFree(env);
        }

        const auto concurrentCloneRaw1 = measureConcurrentMedian([&] { return MeasureConcurrentCloneRaw(rawEnv, 1, concurrentOwnedIterations); });
        const auto concurrentCloneCpp1 = measureConcurrentMedian([&] { return MeasureConcurrentCloneCpp(cppEnv, 1, concurrentOwnedIterations); });
        const auto concurrentCloneRaw4 = measureConcurrentMedian([&] { return MeasureConcurrentCloneRaw(rawEnv, concurrentThreads, concurrentOwnedIterations); });
        const auto concurrentCloneCpp4 = measureConcurrentMedian([&] { return MeasureConcurrentCloneCpp(cppEnv, concurrentThreads, concurrentOwnedIterations); });

        Checkpoint("concurrent measurements done");

        std::cout << "\nconcurrent transient DATE access (aggregate wall-clock ns/op, "
                  << concurrentIterations << " iterations/thread)\n";
        std::cout << std::fixed << std::setprecision(1)
                  << "  raw C, 1 thread:    " << concurrentRaw1.nsPerOperation << " (failures " << concurrentRaw1.failures << ")\n"
                  << "  C++ RAII, 1 thread: " << concurrentCpp1.nsPerOperation << " (failures " << concurrentCpp1.failures << ")\n"
                  << "  raw C, 4 threads:   " << concurrentRaw4.nsPerOperation << " (failures " << concurrentRaw4.failures << ")\n"
                  << "  C++ RAII, 4 threads: " << concurrentCpp4.nsPerOperation << " (failures " << concurrentCpp4.failures << ")\n";

        std::cout << "\nconcurrent owned DATE create/free, same environment (aggregate wall-clock ns/op, "
                  << concurrentOwnedIterations << " iterations/thread)\n";
        std::cout << std::fixed << std::setprecision(1)
                  << "  raw C, 1 thread:    " << concurrentOwnedRaw1.nsPerOperation << " (failures " << concurrentOwnedRaw1.failures << ")\n"
                  << "  C++ RAII, 1 thread: " << concurrentOwnedCpp1.nsPerOperation << " (failures " << concurrentOwnedCpp1.failures << ")\n"
                  << "  raw C, 4 threads:   " << concurrentOwnedRaw4.nsPerOperation << " (failures " << concurrentOwnedRaw4.failures << ")\n"
                  << "  C++ RAII, 4 threads: " << concurrentOwnedCpp4.nsPerOperation << " (failures " << concurrentOwnedCpp4.failures << ")\n";
        std::cout << "  per-thread env, raw C, 4 threads:    " << concurrentOwnedRaw4Private.nsPerOperation << " (failures " << concurrentOwnedRaw4Private.failures << ")\n"
                  << "  per-thread env, C++ RAII, 4 threads: " << concurrentOwnedCpp4Private.nsPerOperation << " (failures " << concurrentOwnedCpp4Private.failures << ")\n";
        std::cout << "  (per-thread-environment rows remove both the shared-environment OCI serialization and the\n"
                  << "   shared C++ parent: they measure UNSHARED scaling only, see the parent-link rows for contention)\n";

        std::cout << "\nC++ parent link/unlink, no OCI work in the loop (aggregate wall-clock ns/op, "
                  << parentLinkIterations << " iterations/thread)\n";
        std::cout << std::fixed << std::setprecision(1)
                  << "  control + store + parent, 1 thread:          " << parentLink1.nsPerOperation << '\n'
                  << "  control + store + parent, 4 threads shared:  " << parentLink4Shared.nsPerOperation << '\n'
                  << "  control + store + parent, 4 threads private: " << parentLink4Private.nsPerOperation << '\n'
                  << "  control + parent only, 1 thread:             " << parentOnly1.nsPerOperation << '\n'
                  << "  control + parent only, 4 threads shared:     " << parentOnly4Shared.nsPerOperation << '\n'
                  << "  control + parent only, 4 threads private:    " << parentOnly4Private.nsPerOperation << '\n';
        std::cout << "  (shared = every thread links into the same environment control, as every environment-created\n"
                  << "   scalar does; this is the shared-parent contention gate)\n";

        std::cout << "\nconcurrent DATE clone/free, same environment (aggregate wall-clock ns/op, "
                  << concurrentOwnedIterations << " iterations/thread)\n";
        std::cout << std::fixed << std::setprecision(1)
                  << "  raw C, 1 thread:    " << concurrentCloneRaw1.nsPerOperation << " (failures " << concurrentCloneRaw1.failures << ")\n"
                  << "  C++ RAII, 1 thread: " << concurrentCloneCpp1.nsPerOperation << " (failures " << concurrentCloneCpp1.failures << ")\n"
                  << "  raw C, 4 threads:   " << concurrentCloneRaw4.nsPerOperation << " (failures " << concurrentCloneRaw4.failures << ")\n"
                  << "  C++ RAII, 4 threads: " << concurrentCloneCpp4.nsPerOperation << " (failures " << concurrentCloneCpp4.failures << ")\n";

        std::cout << "\ntransient-wrapper diagnostic decomposition (median ns/op; unsupported manual wrapping used only for measurement)\n";
        std::cout << std::fixed << std::setprecision(1)
                  << "  raw C getter only:                        " << rawTransientAccessNs << '\n'
                  << "  control allocation only:                  " << controlOnlyDiagnosticNs << '\n'
                  << "  control + store (C-API store resolution): " << storeOnlyDiagnosticNs << '\n'
                  << "  control + store (pre-resolved):           " << storePreResolvedDiagnosticNs << '\n'
                  << "  control + parent only (no store):         " << parentOnlyDiagnosticNs << '\n'
                  << "  control + store + parent tracking:        " << fullTransientDiagnosticNs << '\n'
                  << "  store increment (pre-resolved):           " << (storePreResolvedDiagnosticNs - controlOnlyDiagnosticNs) << '\n'
                  << "  parent increment (isolated):              " << (parentOnlyDiagnosticNs - controlOnlyDiagnosticNs) << '\n'
                  << "  residual (full - control - store - parent): "
                  << (fullTransientDiagnosticNs - controlOnlyDiagnosticNs
                      - (storePreResolvedDiagnosticNs - controlOnlyDiagnosticNs)
                      - (parentOnlyDiagnosticNs - controlOnlyDiagnosticNs)) << '\n';

        OCI_DateFree(rawSrc);
        OCI_StatementFree(diagStmt);
        OCI_StatementFree(rawStmt);
        OCI_ConnectionFree(rawCon);
        OCI_AuthInfoFree(rawAuth);
        OCI_EnvironmentFree(rawEnv);

        return 0;
    }
    catch (const std::exception& ex)
    {
        std::cerr << "benchmark failed: " << ex.what() << '\n';
        return 1;
    }
}
