// Partage une boucle entre quelques coeurs. f(debut, fin) recoit une tranche de 0..n ; les tranches ne doivent rien ecrire en commun.
#pragma once
#include <algorithm>
#include <atomic>
#ifdef _WIN32
#include <windows.h>
template <class F> void spread(int n, int grain, F f) {
  static const int cores = [] { SYSTEM_INFO s; GetSystemInfo(&s); return (int)s.dwNumberOfProcessors; }();
  int help = std::min({3, cores / 2 - 1, n / grain - 1}); if (help < 1) { if (n > 0) f(0, n); return; }
  struct Job { std::atomic<int> at{0}; int n, step; F* f; void run() { for (int a; (a = at.fetch_add(step)) < n;) (*f)(a, std::min(n, a + step)); } } job; job.n = n; job.step = std::max(grain, n / ((help + 1) * 4)); job.f = &f;
  PTP_WORK w = CreateThreadpoolWork([](PTP_CALLBACK_INSTANCE, void* p, PTP_WORK) { ((Job*)p)->run(); }, &job, 0); if (!w) { f(0, n); return; }
  for (int i = 0; i < help; i++) SubmitThreadpoolWork(w); job.run(); WaitForThreadpoolWorkCallbacks(w, TRUE); CloseThreadpoolWork(w);
}
#else
template <class F> void spread(int n, int, F f) { if (n > 0) f(0, n); }
#endif
