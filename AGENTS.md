# RM-EC 开发约定

- Horco 是 Board C、DM-MC02 及后续板卡默认的烧录器和调试器。ST-LINK 用于 Horco 不可用、操作不兼容或需要备用链路的场景，使用时记录原因。 [探针选择与板端入口](tools/debug/README.md)

- 修改 Platform、BSP、Components 或开展板端验证前，先阅读项目技能 [`rmec-development`](.agents/skills/rmec-development/SKILL.md)。
- 涉及 Flash 备份、写入门禁、恢复或读回异常时，同时阅读 [`rmec-flash-readback`](.agents/skills/rmec-flash-readback/SKILL.md)。
- 阶段任务决定本轮允许的实板操作范围。保留已有工作区改动，修改限于当前任务并用对应证据验证。
- 禁止破坏性 Git 操作。提交和推送须在用户已明确授权的范围内，持续推进同样沿用既有授权和 PR 流程。
- 接收或分发工作包时，读取 [项目台账](docs/development/project-status.md)、[工作流规范](docs/development/collaboration.md)和[任务模板](docs/development/work-package-template.md)。使用已有子系统工作流，按项目规范交付远端分支、PR、CI 和验证记录。
- 工作包完成后执行[持续推进闭环](docs/development/collaboration.md#持续推进)，验证并登记交付，随后开始路线中优先级最高且可独立执行的工作。现场前置条件与独立复审只限制依赖它们的工作。
