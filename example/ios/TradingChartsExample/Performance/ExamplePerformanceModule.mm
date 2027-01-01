#import <ExamplePerformanceSpec/ExamplePerformanceSpec.h>
#import <React/RCTInvalidating.h>
#import <React/RCTInitializing.h>
#import <React-RCTAppDelegate/RCTDefaultReactNativeFactoryDelegate.h>
#import "TradingCharts-Swift.h"
#import <ReactCommon/RCTTurboModule.h>

#import "TradingChartsExample-Swift.h"

#if TARGET_OS_SIMULATOR
@interface ExamplePresentationSource : NSObject <PerformancePresentationSource>
#else
@interface ExamplePresentationSource : NSObject <MetalBenchmarkSource>
@property(nonatomic, weak) TCChartHostView *chart;
#endif
@end

@implementation ExamplePresentationSource
#if !TARGET_OS_SIMULATOR
- (UIView *)makeChart:(CGRect)frame {
  TCChartHostView *host = [[TCChartHostView alloc] initWithFrame:frame];
  self.chart = host;
  return host;
}
- (void)configure:(NSString *)name json:(NSString *)json history:(NSArray<NSNumber *> *)history {
  self.chart.diagnosticsChartId = name;
  [self.chart applyConfigJson:json];
  [self.chart applyHistory:history];
}
- (void)update:(NSArray<NSNumber *> *)candle { [self.chart applyCandle:candle]; }
- (NSDictionary *)pipelineMetrics { return self.chart.diagnosticsPipelines; }
#endif
- (NSString *)observe:(NSString *)chartId
                frame:(void (^)(double))frame
           completion:(void (^)(double, NSInteger, NSInteger, NSInteger, NSInteger, NSInteger, NSInteger))completion
           connection:(void (^)(BOOL))connection {
  return [TCChartPresentationDiagnostics.shared observe:chartId frame:frame completion:completion connection:connection];
}
- (void)removeObserver:(NSString *)token {
  [TCChartPresentationDiagnostics.shared removeObserver:token];
}
@end

@interface ExamplePerformanceModule : NativeExamplePerformanceSpecBase <NativeExamplePerformanceSpec, RCTInvalidating, RCTInitializing>
@end

@implementation ExamplePerformanceModule {
  ExamplePerformanceService *_service;
}

RCT_EXPORT_MODULE(ExamplePerformance)

+ (BOOL)requiresMainQueueSetup { return YES; }

- (void)initialize {
  __weak ExamplePerformanceModule *weakSelf = self;
  _service = [[ExamplePerformanceService alloc]
      initWithPresentationSource:[ExamplePresentationSource new]
                            emit:^(NSDictionary *sample) {
                              [weakSelf emitOnSample:sample];
                            }];
}

- (void)dealloc { [_service invalidate]; }

- (void)getThreads:(RCTPromiseResolveBlock)resolve reject:(RCTPromiseRejectBlock)reject {
  [_service getThreads:^(NSArray<NSDictionary *> *threads) {
    if (threads != nil) {
      resolve(threads);
    } else {
      reject(@"E_THREADS_UNAVAILABLE", @"Could not enumerate application threads", nil);
    }
  }];
}

- (void)start:(NSString *)subscriptionId
      chartId:(NSString *)chartId
  threadNames:(NSArray<NSString *> *)threadNames
includeMainThread:(BOOL)includeMainThread
   intervalMs:(double)intervalMs {
  [_service start:subscriptionId chartId:chartId names:threadNames
      includeMain:includeMainThread intervalMs:intervalMs];
}

- (void)stop:(NSString *)subscriptionId { [_service stop:subscriptionId]; }

- (void)acknowledge:(NSString *)subscriptionId sequence:(double)sequence {
  [_service acknowledge:subscriptionId sequence:sequence];
}

- (void)invalidate { [_service invalidate]; }

- (std::shared_ptr<facebook::react::TurboModule>)getTurboModule:
    (const facebook::react::ObjCTurboModule::InitParams &)params {
  return std::make_shared<facebook::react::NativeExamplePerformanceSpecJSI>(params);
}

@end
